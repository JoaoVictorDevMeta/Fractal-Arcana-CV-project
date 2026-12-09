# 🧙 Duelo de Magos

Jogo de duelo de magos para **dois jogadores**, controlado por **visão computacional** com **C++17** e **OpenCV**.

Cada jogador segura uma varinha e desenha uma forma geométrica no ar. Ao reconhecer a forma, o jogo lança o feitiço correspondente em direção ao oponente. Vence quem zerar a vida do adversário primeiro.

---

## Como funciona

A tela é **única**, dividida ao meio:

```
┌──────────────────────┬──────────────────────┐
│                      │                      │
│     JOGADOR 1        │     JOGADOR 2        │
│    (metade esq.)     │    (metade dir.)     │
│                      │                      │
│   ✨ ──► feitiço ──────────────► 💥         │
│                      │                      │
└──────────────────────┴──────────────────────┘
        uma única câmera, imagem espelhada
```

- Uma única câmera captura os dois jogadores lado a lado.
- A imagem é espelhada e dividida verticalmente: o Jogador 1 joga na metade esquerda e o Jogador 2 na metade direita.
- Cada varinha tem uma cor de ponta diferente (ex.: verde e magenta) e é procurada apenas na metade do respectivo jogador.
- Os feitiços atravessam a tela horizontalmente até atingir o oponente.

Pipeline por frame:

```
Câmera → Rastreamento da varinha → Trajetória → Segmentação do gesto
      → Classificação da forma → Feitiço → Lógica de jogo → Renderização
```

## Feitiços

| Forma | Feitiço | Efeito |
|---|---|---|
| Triângulo | Lança de Gelo | Projétil rápido, dano baixo, retarda o alvo |
| Círuclo | Escudo | Bloqueia o próximo projétil |
| Raio (zigue-zague) | Relâmpago | Projétil muito rápido, dano alto, custo alto de mana |
| Linha horizontal | Rajada Arcana | Projétil básico, custo baixo |
| Estrela | Especial | Projétil mais poderoso do jogo |

Os valores de dano, custo de mana e cooldown ficam em `config/config.yaml` e podem ser balanceados sem recompilar.

## Requisitos

**Software**

- Compilador com suporte a C++17 (GCC 9+, Clang 10+ ou MSVC 2019+)
- CMake 3.16 ou superior
- OpenCV 4.x (módulos `core`, `imgproc`, `highgui`, `videoio`, `video`, `imgcodecs`)
- FFmpeg (`ffplay`) no `PATH` para reproduzir os efeitos de áudio OGG/MP3

**Hardware**

- 1 webcam (720p / 60 fps recomendado)
- 2 varinhas com ponta luminosa (LED) de cores bem diferentes
- Ambiente com iluminação estável e fundo sem objetos nas cores das varinhas
- Dica: reduza a exposição da câmera para que o LED apareça como um ponto brilhante e o fundo escureça

## Instalação e build

### Linux (Ubuntu/Debian)

```bash
sudo apt update
sudo apt install build-essential cmake libopencv-dev
git clone <url-do-repositorio> duelo-magos
cd duelo-magos
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

### Windows

1. Instale o OpenCV e defina a variável de ambiente `OpenCV_DIR`.
2. Gere o projeto e compile:

```bash
cmake -S . -B build -DOpenCV_DIR=<caminho-do-opencv>/build
cmake --build build --config Release
```

## Executando

```bash
./build/duelo_magos            # câmera padrão (índice 0)
./build/duelo_magos --camera 1 # outra câmera
```

### Primeira execução: calibração

1. Ao iniciar, o jogo entra no modo de calibração.
2. O Jogador 1 posiciona a varinha na área indicada na metade esquerda; o Jogador 2 faz o mesmo na metade direita.
3. O sistema coleta a faixa de cor HSV de cada varinha e salva em `config/config.yaml`.
4. Se necessário, ajuste as faixas em tempo real pelas barras de controle (trackbars) do modo debug.

## Como jogar

1. Fique na sua metade da tela, com a varinha visível para a câmera.
2. **Pare a varinha por um instante**, desenhe a forma no ar e **pare novamente** para finalizar o gesto.
3. Se a forma for reconhecida, o feitiço é lançado contra o oponente (desde que haja mana e o cooldown permita).
4. Use o **Escudo** (quadrado) para se defender.
5. Zere a vida do adversário para vencer. Partidas são melhor de 3 rodadas (configurável).

Cada jogador começa com **100 de vida** e **100 de mana** (regeneração de 8 por segundo).

### Atalhos de teclado

| Tecla | Ação |
|---|---|
| `C` | Recalibrar cores das varinhas |
| `D` | Ativar/desativar modo debug |
| `R` | Reiniciar partida |
| `Espaço` | Pausar |
| `ESC` | Sair (salva o combate em andamento) |
| `M` | Voltar ao menu |
| `1`–`5` / `6`–`0` | Lança feitiços do Jogador 1 / Jogador 2 sem a varinha (testes) |

### Recordes

Depois do K.O., o jogo pede um **registro de 3 letras maiúsculas** (como nos fliperamas): digite as letras e aperte `Enter`. O campo já vem com uma sugestão (`AAA`, `AAB`, …), então basta `Enter`; `Backspace` apaga. Combates interrompidos (`M`, `R`, `ESC`) recebem o registro sugerido automaticamente.

Todos os combates ficam em `config/placares.txt`. A tela inicial mostra a tabela **RECORDES** com os 5 últimos combates, do maior para o menor placar: registro, data e hora, jogadores, pontos e `K.O.` ao lado de quem perdeu.

Pontuação: 10 por ponto de dano, +150 por especial que acerta, +50 por bloqueio, +100 por perfurar escudo e, no K.O., +1000 com bônus de tempo e **bônus de vida** do vencedor (25 por ponto de vida restante; +500 extra com a vida cheia).

## Estrutura do projeto

```
duelo-magos/
├── CMakeLists.txt
├── README.md
├── assets/            # sprites PNG com alpha, música do menu (audio/) e efeitos sonoros (sounds/)
├── config/            # config.yaml (cores HSV, limiares, balanceamento) e placares salvos
├── src/
│   ├── main.cpp       # só lê os argumentos e roda o App
│   ├── core/          # App (loop principal, teclado, placar), AudioPlayer, timer, HSV
│   ├── vision/        # captura, rastreamento da varinha, filtro de Kalman, trajetória
│   ├── gesture/       # pré-processamento, extração de atributos, classificador de formas
│   ├── game/          # Match (regras, pontuação), especiais, menu, tela do duelo, placar salvo
│   └── render/        # arena, animações dos magos, efeitos dos especiais, HUD, widgets
└── tests/             # testes unitários e dataset de gestos
```

## Diagrama de classes

O código está dividido em três visões que cobrem todas as classes, structs, enums e módulos ativos em `src/`. Legenda das setas:

- `*--` (losango cheio): composição, o objeto é dono do outro.
- `o--`: agregação, guarda uma cópia ou uma lista.
- `-->`: associação direta (campo/tipo de estado).
- `..>` (tracejada): dependência (usa ou produz).
- `<<módulo>>`: arquivo com funções livres (sem classe).

### 1. Arquitetura: loop principal, áudio, visão, gestos e telas

`App` é dono do ciclo de vida do jogo: lê a câmera (`Camera`), rastreia as duas varinhas (`SplitScreen`), classifica traços em formas (`ShapeClassifier`), controla música e efeitos sonoros (`AudioPlayer`) e alterna entre o menu (`MenuUI`) e o combate (`DuelScreen` + `Match`).

```mermaid
classDiagram
    direction LR

    class AppOptions {
        +int camera
        +string scoreFile
        +string titleMusicFile
    }
    class App {
        -bool inDuel_
        -bool paused_
        -bool debug_
        -bool matchRecorded_
        -bool titleMusicActive_
        +init() bool
        +run() int
        -step_() bool
        -handleStrokes_()
        -updateDuel_(dt)
        -present_()
        -handleKey_(key) bool
        -onKnockout_()
        -finishMatch_()
        -savePending_(id)
        -syncMenuMusic_()
        -playSpellSound_(player, shape)
    }
    class AudioPlayer {
        -atomic~bool~ playing_
        +playLoop(wavPath) bool
        +playOneShot(audioPath, volumePercent, gain)$ bool
        +playSequence(clips) bool
        +stop()
        +isPlaying() bool
    }
    class AudioClip {
        +string path
        +int volumePercent
        +float gain
        +int delayBeforeMs
    }
    class FrameTimer {
        +reset()
        +tick() double
        +dt() double
        +now() double
    }
    class Camera {
        +open(index, w, h, fps) bool
        +read(out) bool
        +close()
        +isOpen() bool
    }
    class SplitScreen {
        +update(frame, t)
        +draw(frame)
        +clearPens()
        +setPenDown(down)
        +combinedMask() Mat
        +player(i) PlayerView
        +zone(i) Rect
    }
    class PlayerView {
        +Detection det
        +Tracked trk
    }
    class WandDetector {
        +HsvRange range
        +double minArea
        +detect(bgr, maskOut) Detection
    }
    class HsvRange {
        +int hLo, hHi
        +int sLo, sHi
        +int vLo, vHi
    }
    class WandKalman {
        +int maxLost
        +float processNoisePos
        +float processNoiseVel
        +float measureNoise
        +update(d, t) Tracked
        +reset()
    }
    class AirPen {
        +Mat canvas
        +bool penDown
        +reset(size)
        +update(d)
        +renderAssistant(frame)
        +hasFinishedStroke() bool
        +getStroke() vector~Point2f~
        +resetStroke()
    }
    class StrokeAssistant {
        +float snapRadius
        +smoothStroke(raw, passes) vector~Point2f~
        +totalLength(pts) float
        +renderOverlay(frame, stroke)
    }
    class Detection {
        +bool found
        +Point2f center
        +double area
        +Rect bbox
    }
    class Tracked {
        +bool valid
        +bool detected
        +Point2f pos
        +Point2f vel
    }
    class ShapeClassifier {
        +classify(rawPoints) ShapeResult
    }
    class FeatureExtractor {
        +extract(pts) ShapeFeatures
        +equiDistPts(pts, n)$ vector~Point2f~
        +normalize(pts)$ vector~Point2f~
    }
    class ShapeFeatures {
        +bool closed
        +int numVertices
        +float circularity
        +float aspectRatio
        +int turns
        +float starTipRatio
    }
    class ShapeResult {
        +Shape shape
        +float confidence
        +string resultText
    }
    class GameScreen {
        <<enumeration>>
        Title
        Info
        CharacterSelect
        DuelReady
    }
    class MenuUI {
        -GameScreen screen_
        -int chosen_
        -bool glowEnabled_
        +loadCharacters(dir) bool
        +update(size, p1, p2, dt)
        +draw(frame)
        +onMouseClick(x, y, size)
        +onMouseMove(x, y)
        +setScreen(s)
        +setScoreboard(rows)
        +characterId(idx) string
        +characterPortrait(idx) Mat
    }
    class CharacterDef {
        +string id
        +string name
        +string selectImage
        +string playerImage
        +string title
        +Mat portrait
        +Rect cardRect
    }
    class DuelScreen {
        +begin(menu, match, assets)
        +onGesture(p, result, match) bool
        +tick(dt)
        +render(display, frame, game, match, assets, debug, glow)
        +side(p) CombatSide
    }
    class CombatSide {
        +string name
        +Mat portrait
        +SpecialKind special
    }
    class Match {
        +update(dt)
        +cast(player, shape) bool
        +reset()
        +score(p) int
        +winner() int
    }
    class Assets {
        +vector~Mat~ wizard
        +vector~Mat~ specialFrames
        +BarSkin healthBar
        +BarSkin manaBar
        +load(dir, p1File, p2File, p1Id, p2Id) bool
    }
    class BarSkin {
        +Mat frame
        +Mat fill
        +Rect slot
        +valid() bool
    }
    class ScoreStore {
        -string path_
        +load() bool
        +append(rec) bool
        +recentBest(n) vector~ScoreRecord~
        +nextId() string
        +nowString()$ string
        +cleanId(id)$ string
    }
    class ScoreRecord {
        +string id
        +string when
        +string name
        +int score
        +int winner
        +best() int
    }
    class InitialsEntry {
        +start(suggestion)
        +reset()
        +handleKey(key, confirmed) bool
        +id() string
        +markSaved(id)
        +draw(img, time)
    }

    App *-- AppOptions
    App *-- Camera
    App *-- SplitScreen
    App *-- MenuUI
    App *-- ShapeClassifier
    App *-- Match
    App *-- Assets
    App *-- DuelScreen
    App *-- ScoreStore
    App *-- InitialsEntry
    App *-- FrameTimer
    App "1" *-- "2" AudioPlayer : musica do menu e sons dos feiticos
    App o-- ScoreRecord : combate pendente
    AudioPlayer ..> AudioClip : playSequence

    SplitScreen "1" *-- "2" WandDetector
    SplitScreen "1" *-- "2" WandKalman
    SplitScreen "1" *-- "2" AirPen
    SplitScreen "1" *-- "2" PlayerView
    PlayerView *-- Detection
    PlayerView *-- Tracked
    WandDetector *-- HsvRange
    WandDetector ..> Detection : produz
    WandKalman ..> Tracked : produz
    AirPen *-- StrokeAssistant
    AirPen ..> Detection : usa

    ShapeClassifier *-- FeatureExtractor
    FeatureExtractor ..> ShapeFeatures : extrai
    ShapeClassifier ..> ShapeFeatures : avalia
    ShapeClassifier ..> ShapeResult : produz

    MenuUI *-- AudioPlayer : efeitos do menu
    MenuUI --> GameScreen
    MenuUI "1" *-- "6" CharacterDef
    MenuUI o-- ScoreRecord : tabela de recordes
    MenuUI ..> Tracked : varinhas no menu

    DuelScreen "1" *-- "2" CombatSide
    DuelScreen ..> Match
    DuelScreen ..> Assets
    DuelScreen ..> SplitScreen
    DuelScreen ..> ShapeResult

    ScoreStore "1" *-- "*" ScoreRecord
    InitialsEntry ..> ScoreStore : cleanId
    Assets "1" *-- "2" BarSkin
```

### 2. Regras do combate (`game/`)

`Match` é a fonte da verdade da luta: vida, mana, recarga, projéteis em voo, especiais, textos flutuantes de combate e pontuação. Feitiços comuns vêm da tabela `spellTable()` e os especiais de cada personagem, de `specialDef()`.

```mermaid
classDiagram
    direction LR

    class Match {
        -float time_
        -MatchState state_
        -int score_
        -int lastLifeBonus_
        +update(dt)
        +cast(player, shape) bool
        +reset()
        +setSpecial(p, kind)
        +special(p) SpecialKind
        +anim(p) FighterAnim
        +projectiles() vector~Projectile~
        +combatTexts() vector~CombatText~
        +score(p) int
        +lastLifeBonus() int
        +winner() int
        +inIntro() bool
        -hit_(projectile)
        -koBonus_(winner)
    }
    class Player {
        +float health
        +float mana
        +float cooldown
        +float shieldTime
        +int shieldBlocks
        +float hitAnim
        +float castAnim
        +float koTime
        +SpecialKind special
    }
    class Projectile {
        +int owner
        +SpellType type
        +float damage
        +float travelTime
        +float t
        +SpecialKind special
    }
    class CombatText {
        +int player
        +CombatTextKind kind
        +string text
        +float age
    }
    class CombatTextKind {
        <<enumeration>>
        Damage
        Blocked
        Heal
        Mana
        Drain
        Pierce
    }
    class FighterAnim {
        +float hitT
        +float hitPower
        +float hitFlash
        +float castT
        +float koT
        +float victoryT
        +SpellType castType
        +SpecialKind special
    }
    class SpellDef {
        +string name
        +SpellType type
        +float manaCost
        +float damage
        +float travelTime
        +float duration
        +int blocks
    }
    class SpecialDef {
        +string name
        +string effect
        +float damage
        +float travelTime
        +float launchDelay
        +int shots
        +float shotGap
        +bool pierceShield
        +float drainMana
        +float healSelf
        +float refundMana
    }
    class Shape {
        <<enumeration>>
        Linha
        Raio
        Circulo
        Triangulo
        Estrela
        Nenhum
    }
    class SpellType {
        <<enumeration>>
        Nenhum
        AtaqueFraco
        AtaqueMedio
        AtaqueForte
        Escudo
        AtaqueEspecial
    }
    class SpecialKind {
        <<enumeration>>
        Padrao
        ChuvaDeCodigo
        OlhoQueTudoVe
        CargaDoGeneral
        SobrecargaSistema
        FuriaDaFloresta
        SingularidadeMana
    }
    class MatchState {
        <<enumeration>>
        Running
        Player0Won
        Player1Won
    }

    Match "1" *-- "2" Player
    Match "1" *-- "*" Projectile
    Match "1" *-- "*" CombatText
    Match ..> FighterAnim : anim(p)
    Match --> MatchState
    Match ..> SpellDef : spellFor(shape)
    Match ..> SpecialDef : specialDef(kind)
    CombatText --> CombatTextKind
    SpellDef --> SpellType
    SpellDef ..> Shape : uma por forma
    SpecialDef ..> SpecialKind : uma por personagem
    Player --> SpecialKind
    Projectile --> SpellType
    Projectile --> SpecialKind
    FighterAnim --> SpellType
    FighterAnim --> SpecialKind
```

### 3. Renderização e interface (`render/`)

O desenho é feito por módulos de funções livres que apenas leem o estado (`Match`, `Assets`) e pintam numa `cv::Mat`.

```mermaid
classDiagram
    direction TB

    class App
    class DuelScreen
    class MenuUI
    class InitialsEntry

    class hud {
        <<módulo>>
        +drawGame(view, match, assets, glow)
        +statBarSize(assets, maxSize) Size
        +drawStatBar(dst, assets, kind, side, v01, rect, label)
        +arenaProjectileX(pr, width) int
    }
    class BarKind {
        <<enumeration>>
        Health
        Mana
    }
    class combat_ui {
        <<módulo>>
        +drawCombatHud(hud, match, assets, side)
        +drawCameraFrame(display, rect, p, side, match, status, ok, age)
    }
    class fighter_anim {
        <<módulo>>
        +drawFighter(view, spr, side, feet, anim, style, time, afterimages) Point
        +superDarken(anim) float
        +drawKOBanner(view, koT)
        +moveStyleFor(id) MoveStyle
        +moveAccent(style) Scalar
    }
    class special_fx {
        <<módulo>>
        +specialColor(kind) Scalar
        +drawSuperCutIn(img, side, t, portrait, name, kind)
        +drawSpecialProjectile(view, kind, c, dir, time, H)
        +drawMaxwellTiger(view, frames, dir, t, xFrom, xTo, H, time)
        +drawHolyCross(view, xTarget, t, H, time)
        +drawNeriCross(view, frames, dir, t, xFrom, xTo, H, time)
        +drawNeriPhone(view, frames, groundCenter, H)
        +drawIntegralWave(view, xFrom, xTo, front, H, time)
        +drawScreenBug(img, cx, time, seed)
    }
    class sprites {
        <<módulo>>
        +loadSprite(path, height) Mat
        +loadStrip(path, frameW, height) vector~Mat~
        +loadWizardFrames(path, out) bool
        +loadBarSkin(path, frameWidth, out) bool
        +drawSprite(dst, spr, center)
        +coverCrop(src, size, focusY) Mat
        +cropToAlpha(src) Mat
    }
    class ui_widgets {
        <<módulo>>
        +playerColor(p) Scalar
        +fillTranslucent(img, rect, col, alpha)
        +panel(img, rect, accent)
        +panelTitle(img, rect, title, accent, scale)
        +wrapText(text, font, scale, thick, maxW)
        +putWrapped(img, text, org, maxW, font, scale, col) int
        +fitScale(text, font, maxScale, thick, maxW) double
        +drawShapeIcon(img, shape, box, col)
        +drawStar(img, c, r, col)
        +pausedOverlay(img)
    }
    class pixel_fx {
        <<módulo>>
        +pix(v, x, y, px, col)
        +pixelText(v, s, tl, px, col)
        +outlinedText(img, s, org, font, scale, fg, thick)
    }
    class MoveStyle {
        <<enumeration>>
        Padrao
        Derzu
        Neri
        Menegueti
        Venegas
        Baltar
        Subramana
    }

    App ..> ui_widgets : pausedOverlay
    DuelScreen ..> combat_ui
    DuelScreen ..> hud
    DuelScreen ..> special_fx : cut-in e bug do Derzu
    hud ..> BarKind
    hud ..> fighter_anim : magos animados
    hud ..> special_fx : projeteis especiais
    hud ..> sprites
    fighter_anim --> MoveStyle
    combat_ui ..> ui_widgets
    MenuUI ..> ui_widgets
    MenuUI ..> special_fx : cores dos especiais
    MenuUI ..> sprites : retratos e previews
    MenuUI ..> pixel_fx : tabela de recordes
    InitialsEntry ..> pixel_fx
    special_fx ..> pixel_fx
    special_fx ..> sprites
```

> Fora dos diagramas: `ScoreManager`, `GameManager`, `Menu` (`game/`), `config.h`, `calibration.h` e `wand_tracker.h` estão vazios, e `gestureManager` (`gesture/`) não é usado. São esboços antigos que podem ser removidos ou implementados.

## Como o reconhecimento funciona

**Rastreamento:** flip do frame, conversão para HSV, `inRange` por jogador (dentro da sua metade), limpeza morfológica, maior contorno e centroide via `moments`. Um filtro de Kalman suaviza o movimento e preenche pequenas perdas de detecção.

**Gesto:** a trajetória é reamostrada em 64 pontos equidistantes e normalizada em escala e posição. O gesto começa e termina por pausas da varinha.

**Classificação:** combina um classificador geométrico (`approxPolyDP`, circularidade, `fitEllipse`, `fitLine`, ângulos entre segmentos) com comparação por templates. Gestos abaixo do limiar de confiança são rejeitados.

Detalhes completos estão no documento de especificação do projeto.

## Metas de desempenho

| Métrica | Meta |
|---|---|
| Taxa de quadros | ≥ 30 FPS |
| Latência do fim do gesto até o feitiço | ≤ 150 ms |
| Acurácia de reconhecimento | ≥ 90% por forma |
| Falsos positivos | < 5% |

## Solução de problemas

| Problema | O que tentar |
|---|---|
| A varinha não é detectada | Recalibre (`C`), reduza a exposição da câmera, evite fundos com a mesma cor da ponta |
| As varinhas se confundem | Use cores mais distantes no matiz (ex.: verde e magenta) |
| Feitiços disparando sem querer | Aumente o tempo de pausa e o limiar de confiança no `config.yaml` |
| Formas não reconhecidas | Desenhe maior e mais devagar; confira a trajetória no modo debug (`D`) |
| FPS baixo | Compile em Release, reduza a resolução de processamento, feche outros apps que usem a câmera |

## Roadmap

- [+-] M1: captura e rastreamento de uma varinha com calibração
- [ ] M2: duas varinhas, ROI por jogador, filtro de Kalman
- [x] M3: segmentação de gestos e classificador de formas básicas
- [ ] M4: raio, reforço por template e matriz de confusão
- [ ] M5: lógica de jogo (vida, mana, projéteis, colisão, escudo)
- [ ] M6: renderização completa (sprites, HUD, menus)
- [ ] M7: polimento, playtests e balanceamento

## Ideias futuras

- Multiplayer em rede com uma câmera por jogador
- Novos feitiços e combos de formas
- Rastreamento sem LED (varinha reflexiva/IR)
- Efeitos sonoros e partículas

## Licença

Defina a licença do projeto (ex.: MIT) e adicione o arquivo `LICENSE`.
