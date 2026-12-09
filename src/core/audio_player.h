#pragma once
#include <atomic>
#include <string>
#include <vector>
#ifndef _WIN32
#include <mutex>
#include <thread>
#endif

struct AudioClip
{
    std::string path;
    int volumePercent = 100;
    float gain = 1.f;
    int delayBeforeMs = 0; // milliseconds after the previous clip starts
};

// Reprodutor de musica de fundo em loop continuo (arquivos WAV PCM).
// Usa os recursos nativos do sistema operacional, sem dependencias externas:
//   - Windows: PlaySoundW (winmm)
//   - Linux:   pw-play / paplay / aplay / ffplay
//   - macOS:   afplay
class AudioPlayer
{
public:
    AudioPlayer() = default;
    ~AudioPlayer();

    AudioPlayer(const AudioPlayer &) = delete;
    AudioPlayer &operator=(const AudioPlayer &) = delete;

    // Inicia (ou reinicia do comeco) a reproducao continua do arquivo WAV.
    // Retorna false se o arquivo nao existir ou o sistema nao puder reproduzir.
    bool playLoop(const std::string &wavPath);

    // Reproduz um efeito de audio uma vez usando ffplay.
    static bool playOneShot(const std::string &audioPath, int volumePercent = 100, float gain = 1.f);
    bool playSequence(std::vector<AudioClip> clips) const;

    // Interrompe imediatamente a reproducao atual.
    void stop();

    bool isPlaying() const { return playing_.load(); }

private:
    std::atomic<bool> playing_{false};

#ifndef _WIN32
    void loopWorker_(std::string path);
    std::thread worker_;
    std::mutex pidMutex_;
    int childPid_ = -1;
#endif
};
