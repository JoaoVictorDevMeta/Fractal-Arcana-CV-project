#include "core/app.h"
#include "core/hsv_range.h"
#include "render/ui_widgets.h"
#include <opencv2/highgui.hpp>
#include <algorithm>
#include <cstdio>
#include <utility>
#include <vector>

App::App(AppOptions opt) : opt_(std::move(opt)), scores_(opt_.scoreFile) {}

bool App::init()
{
    if (!cam_.open(opt_.camera))
    {
        std::fprintf(stderr, "Erro: nao abriu a camera %d\n", opt_.camera);
        return false;
    }

    // cores das varinhas: P1 calibrada em config/, P2 verde por padrao
    game_.detector[1].range = HsvRange{40, 85, 110, 255, 100, 255};
    if (!loadRange("config/vision_p1.yaml", game_.detector[0].range))
        loadRange("config/vision.yaml", game_.detector[0].range);
    loadRange("config/vision_p2.yaml", game_.detector[1].range);

    menu_.loadCharacters("assets");

    // tabela de recordes com os combates das sessoes anteriores
    scores_.load();
    menu_.setScoreboard(scores_.recentBest(5));

    cv::namedWindow(kWindow, cv::WINDOW_NORMAL);
    cv::resizeWindow(kWindow, 960, 600);
    cv::setMouseCallback(kWindow, &App::onMouse_, this);
    game_.setSplitEnabled(false); // menus usam tela inteira; duelo usa split-screen
    cam_.setExtraSaturation(menu_.extraSaturationEnabled());
    syncMenuMusic_();
    return true;
}

int App::run()
{
    while (step_())
    {
    }
    menuMusic_.stop();
    titleMusicActive_ = false;
    finishMatch_(); // camera fechou ou ESC no meio do duelo: o combate tambem fica salvo
    cam_.close();
    return 0;
}

void App::onMouse_(int event, int x, int y, int, void *self)
{
    auto *app = static_cast<App *>(self);
    if (!app)
        return;
    if (event == cv::EVENT_MOUSEMOVE)
        app->menu_.onMouseMove(x, y);
    else if (event == cv::EVENT_LBUTTONDOWN)
    {
        app->menu_.onMouseClick(x, y, app->frameSize_);
        app->cam_.setExtraSaturation(app->menu_.extraSaturationEnabled());
        app->syncMenuMusic_();
    }
}

bool App::step_()
{
    if (!cam_.read(frame_))
        return false;
    frameSize_ = frame_.size();
    const bool wasInDuel = menu_.screen() == GameScreen::DuelReady;

    const double dt = timer_.tick();
    game_.setSplitEnabled(menu_.screen() == GameScreen::DuelReady);
    if (!paused_)
    {
        game_.update(frame_, timer_.now()); // deteccao + Kalman das duas varinhas
        duel_.tick(dt);
        handleStrokes_();
    }

    if (menu_.screen() == GameScreen::DuelReady)
        updateDuel_(dt);
    else
    {
        inDuel_ = false; // permite trocar de personagem no proximo duelo
        if (!paused_)
            menu_.update(frame_.size(), game_.player(0).trk, game_.player(1).trk, dt);
    }
    cam_.setExtraSaturation(menu_.extraSaturationEnabled());
    syncMenuMusic_();

    present_();
    if (!handleKey_(cv::waitKey(1)))
        return false;
    syncMenuMusic_();

    // saiu do duelo (tecla M ou clique em "Menu"): o combate e salvo mesmo sem registro
    if (wasInDuel && menu_.screen() != GameScreen::DuelReady)
        finishMatch_();
    return true;
}

void App::handleStrokes_()
{
    for (int p = 0; p < 2; ++p)
    {
        AirPen &pen = game_.pen[p];
        if (!pen.hasFinishedStroke())
            continue;
        if (menu_.screen() == GameScreen::DuelReady)
        {
            std::vector<cv::Point2f> stroke = pen.getStroke();
            const ShapeResult result = classifier_.classify(stroke);
            if (duel_.onGesture(p, result, match_))
                playSpellSound_(p, result.shape);
        }
        pen.resetStroke();
        pen.canvas.setTo(cv::Scalar::all(0));
    }
}

void App::updateDuel_(double dt)
{
    if (!inDuel_) // primeiro quadro do duelo
    {
        duel_.begin(menu_, match_, assets_);
        inDuel_ = true;
        matchRecorded_ = false;
        entry_.reset();
    }
    if (!paused_)
    {
        // media exponencial do dt (com teto): evita saltos quando um frame demora mais
        matchDt_ += (std::min(dt, 0.1) - matchDt_) * 0.2;
        match_.update(matchDt_);
    }
    if (!matchRecorded_ && match_.state() != MatchState::Running) // nocaute
        onKnockout_();
}

void App::present_()
{
    if (menu_.screen() != GameScreen::DuelReady)
    {
        menu_.draw(frame_);
        if (paused_)
            ui::pausedOverlay(frame_);
        cv::imshow(kWindow, frame_);
        return;
    }
    cv::Mat display;
    duel_.render(display, frame_, game_, match_, assets_, debug_, menu_.glowEnabled());
    entry_.draw(display, float(timer_.now())); // registro de 3 letras depois do K.O.
    if (paused_)
        ui::pausedOverlay(display);
    cv::imshow(kWindow, display);
}

bool App::handleKey_(int key)
{
    // registrando o combate: as letras vao para o registro (R, M e D nao funcionam ate o Enter)
    if (entry_.typing() && key >= 0 && key != 27)
    {
        bool confirmed = false;
        entry_.handleKey(key, confirmed);
        if (confirmed)
            savePending_(entry_.id());
        return true;
    }

    switch (key)
    {
    case 27: // ESC: salva o combate em andamento (ou o registro digitado) e sai
        finishMatch_();
        return false;
    case 'r':
    case 'R':
        finishMatch_();
        menu_.resetSelection();
        match_.reset();
        matchRecorded_ = false;
        entry_.reset();
        break;
    case ' ':
        paused_ = !paused_;
        break;
    case 'm':
    case 'M':
        menu_.setScreen(GameScreen::Title);
        break;
    case 'd':
    case 'D':
        debug_ = !debug_;
        if (!debug_)
            cv::destroyWindow("Mascaras");
        break;
    default:
        // teclado simula o classificador para testes sem varinha:
        // P1: 1=Linha 2=Raio 3=Circulo 4=Triangulo 5=Estrela | P2: 6..9 e 0=Estrela
        if (key >= '1' && key <= '5')
        {
            const Shape shape = static_cast<Shape>(key - '1');
            if (match_.cast(0, shape))
                playSpellSound_(0, shape);
        }
        else if (key >= '6' && key <= '9')
        {
            const Shape shape = static_cast<Shape>(key - '6');
            if (match_.cast(1, shape))
                playSpellSound_(1, shape);
        }
        else if (key == '0')
        {
            if (match_.cast(1, Shape::Estrela))
                playSpellSound_(1, Shape::Estrela);
        }
        break;
    }
    return true;
}

ScoreRecord App::currentRecord_() const
{
    ScoreRecord rec;
    rec.when = ScoreStore::nowString();
    for (int p = 0; p < 2; ++p)
    {
        rec.name[p] = duel_.side(p).name;
        rec.score[p] = match_.score(p);
    }
    rec.winner = match_.winner();
    return rec;
}

void App::onKnockout_()
{
    pending_ = currentRecord_(); // a hora do combate e a do K.O., nao a do registro
    hasPending_ = true;
    matchRecorded_ = true;
    entry_.start(scores_.nextId()); // sugestao: proximo registro livre (AAA, AAB...)
}

void App::savePending_(const std::string &id)
{
    if (!hasPending_)
        return;
    pending_.id = id;
    scores_.append(pending_); // grava no arquivo na hora
    hasPending_ = false;
    entry_.markSaved(ScoreStore::cleanId(id));
    menu_.setScoreboard(scores_.recentBest(5));
}

void App::finishMatch_()
{
    if (hasPending_) // K.O. sem o Enter: usa o que foi digitado (completado com a sugestao)
    {
        savePending_(entry_.id());
        return;
    }
    // interrompido depois da abertura: salva com o proximo registro livre
    if (inDuel_ && !matchRecorded_ && match_.time() > kIntroTime)
    {
        ScoreRecord rec = currentRecord_();
        rec.id = scores_.nextId();
        scores_.append(rec);
        matchRecorded_ = true;
        menu_.setScoreboard(scores_.recentBest(5));
    }
}

void App::syncMenuMusic_()
{
    const bool onTitle = (menu_.screen() == GameScreen::Title);
    if (onTitle == titleMusicActive_)
        return;
    titleMusicActive_ = onTitle;
    if (onTitle)
        menuMusic_.playLoop(opt_.titleMusicFile);
    else
        menuMusic_.stop();
}

void App::playSpellSound_(int player, Shape shape)
{
    if (shape == Shape::Estrela)
    {
        if (match_.special(player) == SpecialKind::SingularidadeMana)
        {
            spellSounds_.playSequence({
                {"assets/sounds/especial_init.mp3", 100, 1.f, 0},
                {"assets/sounds/special_anand.mp3", 100, 1.15f, 2000},
            });
        }
        else if (match_.special(player) == SpecialKind::OlhoQueTudoVe)
        {
            spellSounds_.playSequence({
                {"assets/sounds/especial_init.mp3", 100, 1.f, 0},
                {"assets/sounds/special_menegueti.mp3", 100, 1.f, 2000},
            });
        }
        else if (match_.special(player) == SpecialKind::CargaDoGeneral)
        {
            spellSounds_.playOneShot("assets/sounds/special_venegas.mp3");
        }
        else if (match_.special(player) == SpecialKind::SobrecargaSistema)
        {
            spellSounds_.playOneShot("assets/sounds/special_neri.mp3", 100, 4.f);
        }
        else if (match_.special(player) == SpecialKind::FuriaDaFloresta)
        {
            spellSounds_.playSequence({
                {"assets/sounds/especial_init.mp3", 100, 1.f, 0},
                {"assets/sounds/special_baltar.mp3", 100, 1.f, 1000},
            });
        }
        else if (match_.special(player) == SpecialKind::ChuvaDeCodigo)
        {
            spellSounds_.playOneShot("assets/sounds/special_derzu.mp3");
            spellSounds_.playOneShot("assets/audio/theworld.wav");
        }
        return;
    }

    if (shape == Shape::Circulo)
    {
        spellSounds_.playOneShot("assets/sounds/shieldEffect.mp3");
        return;
    }

    if (shape == Shape::Triangulo)
    {
        spellSounds_.playOneShot("assets/sounds/triangleSpell.mp3");
        return;
    }

    std::string sound;
    switch (shape)
    {
    case Shape::Linha:
        sound = "spell";
        break;
    case Shape::Raio:
        sound = "Ray";
        break;
    default:
        return;
    }

    const int variant = std::uniform_int_distribution<int>(1, 3)(soundRng_);
    const std::string extension = shape == Shape::Raio ? ".ogg" : ".mp3";
    const int volume = shape == Shape::Linha ? 85 : 100;
    spellSounds_.playOneShot("assets/sounds/" + sound + std::to_string(variant) + extension, volume);
}
