#include "core/audio_player.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <thread>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#ifdef _MSC_VER
#pragma comment(lib, "winmm.lib")
#endif
#else
#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <signal.h>
#include <sstream>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace
{
    bool fileReadable(const std::string &path)
    {
        std::ifstream f(path, std::ios::binary);
        return f.good();
    }

#ifdef _WIN32
    std::wstring toWidePath(const std::string &path)
    {
        if (path.empty())
            return {};
        int needed = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.c_str(), -1, nullptr, 0);
        UINT codePage = CP_UTF8;
        DWORD flags = MB_ERR_INVALID_CHARS;
        if (needed <= 0)
        {
            codePage = CP_ACP;
            flags = 0;
            needed = MultiByteToWideChar(codePage, flags, path.c_str(), -1, nullptr, 0);
        }
        if (needed <= 0)
            return {};

        std::wstring wide(static_cast<size_t>(needed), L'\0');
        if (MultiByteToWideChar(codePage, flags, path.c_str(), -1, &wide[0], needed) <= 0)
            return {};
        wide.pop_back();

        const DWORD fullLen = GetFullPathNameW(wide.c_str(), 0, nullptr, nullptr);
        if (fullLen == 0)
            return wide;
        std::wstring full(static_cast<size_t>(fullLen), L'\0');
        const DWORD written = GetFullPathNameW(wide.c_str(), fullLen, &full[0], nullptr);
        if (written == 0 || written >= fullLen)
            return wide;
        full.resize(written);
        return full;
    }

#else
    struct PlayerCommand
    {
        std::string executable;
        std::vector<std::string> args;
    };

    std::string findInPath(const std::string &name)
    {
        const char *envPath = std::getenv("PATH");
        if (!envPath)
            return {};
        std::stringstream ss(envPath);
        std::string dir;
        while (std::getline(ss, dir, ':'))
        {
            if (dir.empty())
                continue;
            const std::string candidate = dir + "/" + name;
            if (access(candidate.c_str(), X_OK) == 0)
                return candidate;
        }
        return {};
    }

    std::vector<PlayerCommand> resolvePlayerCommands()
    {
#ifdef __APPLE__
        const std::vector<PlayerCommand> candidates = {
            {"afplay", {}},
        };
#else
        const std::vector<PlayerCommand> candidates = {
            {"pw-play", {}},
            {"paplay", {}},
            {"aplay", {"-q"}},
            {"ffplay", {"-nodisp", "-autoexit", "-loglevel", "quiet"}},
        };
#endif
        std::vector<PlayerCommand> available;
        for (const auto &cand : candidates)
        {
            const std::string resolved = findInPath(cand.executable);
            if (!resolved.empty())
                available.push_back({resolved, cand.args});
        }
        return available;
    }

#endif
} // namespace

AudioPlayer::~AudioPlayer()
{
    stop();
}

bool AudioPlayer::playLoop(const std::string &wavPath)
{
    stop();

    if (!fileReadable(wavPath))
    {
        std::fprintf(stderr, "Aviso: nao foi possivel abrir o audio %s\n", wavPath.c_str());
        return false;
    }

#ifdef _WIN32
    const std::wstring widePath = toWidePath(wavPath);
    if (widePath.empty())
        return false;

    const DWORD flags = SND_FILENAME | SND_ASYNC | SND_LOOP | SND_NODEFAULT;
    if (!PlaySoundW(widePath.c_str(), nullptr, flags))
    {
        std::fprintf(stderr, "Aviso: falha ao iniciar o audio %s\n", wavPath.c_str());
        return false;
    }
    playing_.store(true);
    return true;
#else
    if (resolvePlayerCommands().empty())
    {
        std::fprintf(stderr, "Aviso: nenhum reprodutor de audio encontrado no PATH (pw-play/paplay/aplay/ffplay)\n");
        return false;
    }

    playing_.store(true);
    worker_ = std::thread(&AudioPlayer::loopWorker_, this, wavPath);
    return true;
#endif
}

bool AudioPlayer::playOneShot(const std::string &audioPath, int volumePercent, float gain)
{
    if (!fileReadable(audioPath))
    {
        std::fprintf(stderr, "Aviso: nao foi possivel abrir o audio %s\n", audioPath.c_str());
        return false;
    }

    volumePercent = std::clamp(volumePercent, 0, 100);
    gain = std::clamp(gain, 0.f, 4.f);

#ifdef _WIN32
    const std::wstring widePath = toWidePath(audioPath);
    if (widePath.empty())
    {
        std::fprintf(stderr, "Aviso: caminho de audio invalido: %s\n", audioPath.c_str());
        return false;
    }

    std::wstring command = L"ffplay.exe -nodisp -autoexit -loglevel quiet -volume " +
                           std::to_wstring(volumePercent) + L" -af \"volume=" +
                           std::to_wstring(gain) + L"\" -i \"";
    for (wchar_t ch : widePath)
    {
        if (ch == L'"')
            command += L'\\';
        command += ch;
    }
    command += L'"';

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(nullptr, &command[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &startup, &process))
    {
        std::fprintf(stderr, "Aviso: ffplay nao esta disponivel para reproduzir %s\n", audioPath.c_str());
        return false;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
#else
    const std::string ffplay = findInPath("ffplay");
    if (ffplay.empty())
    {
        std::fprintf(stderr, "Aviso: ffplay nao esta no PATH; nao foi possivel reproduzir %s\n", audioPath.c_str());
        return false;
    }

    const std::string filter = "volume=" + std::to_string(gain);
    const std::string volume = std::to_string(volumePercent);
    const pid_t pid = fork();
    if (pid < 0)
    {
        std::fprintf(stderr, "Aviso: falha ao iniciar a reproducao de %s\n", audioPath.c_str());
        return false;
    }
    if (pid == 0)
    {
        const int devNull = open("/dev/null", O_RDWR);
        if (devNull >= 0)
        {
            dup2(devNull, STDIN_FILENO);
            dup2(devNull, STDOUT_FILENO);
            dup2(devNull, STDERR_FILENO);
            if (devNull > STDERR_FILENO)
                close(devNull);
        }
        execl(ffplay.c_str(), ffplay.c_str(), "-nodisp", "-autoexit", "-loglevel", "quiet",
              "-volume", volume.c_str(), "-af", filter.c_str(),
              "-i", audioPath.c_str(), static_cast<char *>(nullptr));
        _exit(127);
    }

    std::thread([pid]
                {
                    int status = 0;
                    while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
                    {
                    }
                })
        .detach();
    return true;
#endif
}

bool AudioPlayer::playSequence(std::vector<AudioClip> clips) const
{
    if (clips.empty())
        return false;

    for (AudioClip &clip : clips)
    {
        if (!fileReadable(clip.path))
        {
            std::fprintf(stderr, "Aviso: nao foi possivel abrir o audio %s\n", clip.path.c_str());
            return false;
        }
        clip.volumePercent = std::clamp(clip.volumePercent, 0, 100);
        clip.gain = std::clamp(clip.gain, 0.f, 4.f);
        clip.delayBeforeMs = std::max(0, clip.delayBeforeMs);
    }

#ifdef _WIN32
    if (SearchPathW(nullptr, L"ffplay.exe", nullptr, 0, nullptr, nullptr) == 0)
    {
        std::fprintf(stderr, "Aviso: ffplay nao esta disponivel para reproduzir a sequencia de audio\n");
        return false;
    }
    std::thread([clips = std::move(clips)]
                {
                    for (const AudioClip &clip : clips)
                    {
                        std::this_thread::sleep_for(std::chrono::milliseconds(clip.delayBeforeMs));
                        if (!AudioPlayer::playOneShot(clip.path, clip.volumePercent, clip.gain))
                            return;
                    }
                })
        .detach();
#else
    const std::string ffplay = findInPath("ffplay");
    if (ffplay.empty())
    {
        std::fprintf(stderr, "Aviso: ffplay nao esta no PATH; nao foi possivel reproduzir a sequencia de audio\n");
        return false;
    }
    std::thread([clips = std::move(clips)]
                {
                    for (const AudioClip &clip : clips)
                    {
                        std::this_thread::sleep_for(std::chrono::milliseconds(clip.delayBeforeMs));
                        if (!AudioPlayer::playOneShot(clip.path, clip.volumePercent, clip.gain))
                            return;
                    }
                })
        .detach();
#endif
    return true;
}

void AudioPlayer::stop()
{
#ifdef _WIN32
    if (playing_.exchange(false))
        PlaySoundW(nullptr, nullptr, 0);
#else
    playing_.store(false);
    {
        std::lock_guard<std::mutex> lock(pidMutex_);
        if (childPid_ > 0)
            kill(static_cast<pid_t>(childPid_), SIGTERM);
    }
    if (worker_.joinable())
        worker_.join();
#endif
}

#ifndef _WIN32
void AudioPlayer::loopWorker_(std::string path)
{
    const std::vector<PlayerCommand> commands = resolvePlayerCommands();
    if (commands.empty())
    {
        playing_.store(false);
        return;
    }

    size_t cmdIdx = 0;
    while (playing_.load())
    {
        const PlayerCommand &cmd = commands[cmdIdx];
        const pid_t pid = fork();
        if (pid < 0)
        {
            playing_.store(false);
            return;
        }
        if (pid == 0)
        {
            const int devNull = open("/dev/null", O_RDWR);
            if (devNull >= 0)
            {
                dup2(devNull, STDIN_FILENO);
                dup2(devNull, STDOUT_FILENO);
                dup2(devNull, STDERR_FILENO);
                if (devNull > STDERR_FILENO)
                    close(devNull);
            }
            signal(SIGTERM, SIG_DFL);
            signal(SIGINT, SIG_DFL);

            std::vector<char *> argv;
            argv.reserve(cmd.args.size() + 3);
            argv.push_back(const_cast<char *>(cmd.executable.c_str()));
            for (const auto &a : cmd.args)
                argv.push_back(const_cast<char *>(a.c_str()));
            argv.push_back(const_cast<char *>(path.c_str()));
            argv.push_back(nullptr);

            execv(cmd.executable.c_str(), argv.data());
            _exit(127);
        }

        {
            std::lock_guard<std::mutex> lock(pidMutex_);
            childPid_ = static_cast<int>(pid);
            if (!playing_.load())
                kill(pid, SIGTERM);
        }

        int status = 0;
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
        {
        }

        {
            std::lock_guard<std::mutex> lock(pidMutex_);
            childPid_ = -1;
        }

        if (playing_.load() && (!WIFEXITED(status) || WEXITSTATUS(status) != 0))
        {
            if (cmdIdx + 1 < commands.size())
            {
                ++cmdIdx;
                continue;
            }
            std::fprintf(stderr, "Aviso: erro ao reproduzir o audio %s\n", path.c_str());
            playing_.store(false);
            return;
        }
    }
}
#endif
