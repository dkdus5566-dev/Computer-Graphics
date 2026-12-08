#pragma once
// 게임 진행: 시작 화면 → 미로 탐색(아이템 줍기, 미노타우르스에게 전달, 능력 해금) → 출구로 탈출
#include <functional>
#include <string>
#include <vector>
#include "Ability.h"
#include "Cinematic.h"
#include "ItemModel.h"
#include "Maze.h"
#include "MazeProps.h"
#include "Menu.h"
#include "Mesh.h"
#include "Player.h"
#include "ShadowPuzzle.h"

class Game {
public:
    bool Init();                         // 창을 만든 뒤 한 번: 지도·아이템 모델 불러오기
    void Update(float dt);
    void Draw(int w, int h);

    void KeyDown(unsigned char key);
    void KeyUp(unsigned char key);
    void SpecialDown(int key);
    void SpecialUp(int key);
    void MouseMove(int x, int y, int w, int h);
    void MouseButton(int button, int st, int x, int y, int w, int h);   // 메뉴 클릭
    bool WantsQuit() const { return quit; }

    // ── 능력 코드(Ability)가 쓰는 정보 ──
    bool ItemPosition(char item, float& x, float& z) const;  // 지도에 놓인 위치 (칸 중심)
    bool IsCarried(char item) const;                         // 들고 있는가
    bool IsDelivered(char item) const;                       // 미노타우르스에게 전달했는가 (= 능력 해금)
    bool MinotaurPosition(float& x, float& z) const;         // 미노타우르스 위치 (없으면 false)
    // 대상('M' = 미노타우르스, 아니면 아이템 글자)을 한 가지 색의 실루엣으로 벽을 뚫고 그린다 (더하기 혼합 → 빛나 보임).
    // 3D 장면을 그리는 중(drawWorld)에 부른다. 줍거나 전달한 아이템은 그리지 않는다
    void DrawSilhouette(char target, float r, float g, float b) const;
    void ShowMessage(const std::string& text, float seconds = 3.0f);

    // 저장·불러오기: %LOCALAPPDATA%\MinotaurLabyrinth\save.txt (저장소 밖이라 커밋되지 않는다)
    bool SaveGame();                     // F5
    bool LoadGame();                     // F9, 시작 화면의 C(이어하기)
    static std::string SavePath();
    static std::string DataDir();        // %LOCALAPPDATA%\MinotaurLabyrinth (저장·설정 파일 폴더)
    static bool HasSave();

    Player player;
    Maze   maze;
    float  viewDistance = 4.5f;          // 가시거리: 안개가 완전히 짙어지는 거리 (등불 능력이 늘린다)
    bool   xray = false;                 // 투시 (아르고스의 눈 능력이 켠다)

private:
    enum class State { Title, Prologue, Play, Restore, Ending, Clear };   // Restore: 유물 복원 장면, Ending: 엔딩 시네마틱 재생 중
    struct Item {
        char letter; const char* name; const char* file; float height; float color[3];
        ItemModel model;
        float x = 0, z = 0;
        bool onMap = false, carried = false, delivered = false;
        float foundAt = -100;            // 주운 시각 (유물 패널의 획득 연출)
    };

    void Reset();
    void BeginPlay();                    // 오프닝이 끝나면(또는 건너뛰면) 미로 시작
    void DevStart();                     // 개발자 모드: 오프닝 없이 처음부터 + 유물 4개를 든 채로 시작
    void Interact();                     // E 키
    World MakeWorld(float dt);
    void DrawItem(const Item& it, bool transparent) const;
    void DrawMinotaur() const;
    void DrawPedestal(float x, float z) const;
    void PushOutOfPedestals();           // 단상과 겹치면 밖으로 밀어낸다
    void UpdateFakeWalls(float dt);      // 가짜 벽: 닿으면 서서히 사라진다 (아르고스의 눈 전달 뒤)
    void DrawHud(int w, int h);
    void DrawMinimap(int w, int h);      // 오른쪽 위 원형 미니맵 (주변 약 2칸만)
    void DrawRelicPanel(int w, int h);   // 왼쪽 가운데 세로 유물 패널: 못 찾은 유물은 실루엣, 찾으면 원래 색
    std::string Objective() const;       // 왼쪽 위 띠의 다음 목표 문장

    // ── 메뉴: 시작 화면·일시정지·설정·확인창·탈출 화면 ──
    // screen이 None이 아니면 메뉴가 입력을 받고, 플레이 중이면 시간이 멈춘다 (일시정지)
    enum class Screen { None, Title, Pause, Settings, Confirm, Clear, Unlock };   // Unlock: 새 능력 안내 팝업
    enum class Act { NewGame, Continue, Resume, Save, Load, Settings, ToTitle, Quit,
                     Sensitivity, InvertY, Fov, Fullscreen, HeadBob, SfxVolume, MusicVolume, Back, Yes, No, UnlockOk };
    struct MenuItem { Act act; Menu::Entry entry; };
    std::vector<MenuItem> MenuItems() const;
    void OpenMenu(Screen s, int selected = 0);
    void MenuInput(int up, int side, bool activate, bool back);   // up: −1 위/+1 아래, side: −1 왼쪽/+1 오른쪽
    void Activate(Act a, int side);      // side 0 = Enter, ±1 = 설정 값 바꾸기
    void Ask(const std::string& text, std::function<void()> yes, Screen back, int backSelected);
    void Pause();
    void Resume();
    void ToTitle();
    void DrawMenu(int w, int h);
    Screen screen = Screen::Title;
    int    selected = 0;
    Screen settingsBack = Screen::Title; int settingsBackSel = 0;   // 설정에서 돌아갈 메뉴
    std::string askText; std::function<void()> askYes; Screen askBack = Screen::None; int askBackSel = 0;
    std::string menuNote;                // 메뉴 위의 짧은 알림 (예: "저장했습니다.")
    Menu::Layout menuLayout;             // 마지막으로 그린 메뉴 위치 (마우스 판정)
    float skipHold = 0;                  // 시네마틱에서 Space를 누르고 있는 시간 (kSkipHold초가 되면 건너뛰기)
    bool  skipHeld = false;              // 시네마틱에서 Space를 누르고 있는 중
    Cinematic* CurrentCinematic();       // 지금 재생 중인 시네마틱 (오프닝·복원 장면), 없으면 nullptr
    void  UpdateSkipRing();              // Space를 길게 누르는 정도를 지금 시네마틱에 넘긴다 (원은 Cinematic이 안내 글자 옆에 그림)
    std::string cheatKeys;               // 시작 화면에서 누른 숫자 (최근 4개). "0926"이면 개발자 모드 (이스터에그)

    // ── 설정: %LOCALAPPDATA%\MinotaurLabyrinth\settings.txt, 다음 실행에도 유지 ──
    struct Settings { int sensitivity = 5; bool invertY = false; int fov = 70; bool fullscreen = false; bool headBob = true;
                      int sfxVolume = 10, musicVolume = 10; } settings;   // 효과음·배경음 크기 0~10 (기본 10)
    void LoadSettings();
    void SaveSettings() const;
    void ApplySettings();                // 플레이어 감도·시야각 (Reset 뒤에도 다시 적용)
    bool fullscreenNow = false;

    State state = State::Title;
    Cinematic opening;                   // 오프닝 시네마틱 (Story/opening.txt)
    Cinematic restore[4];                // 유물 복원 장면 (Story/fix_<유물>.txt, items와 같은 순서). 글자 없이 그림만, 빠르게
    std::vector<int> restoreQueue;       // 재생할 복원 장면 (한꺼번에 여러 개를 전달하면 하나씩 이어서)
    int   restoreNow = -1;               // 지금 재생 중인 복원 장면
    std::vector<int> unlockQueue;        // 복원 장면 뒤에 띄울 새 능력 안내 팝업 (items 번호, 전달한 순서대로)
    int   unlockNow = -1;                // 지금 팝업으로 보여 주는 유물
    int   unlockShownMs = 0;             // 팝업을 연 시각 (ms). 잠깐은 확인 입력을 받지 않는다 (장면 건너뛰려고 누르던 Space로 바로 닫히지 않게)
    void  ShowNextUnlock();              // 다음 팝업을 연다. 더 없으면 게임으로 돌아간다

    // ── 소리 (Sound.h) ──
    void  UpdateAudio(float dt);         // 배경 바람·미노타우르스 숨소리 반복, 가끔 나는 미로 소리 (상태에 따라 켜고 끈다)
    void  StepSounds(float dist, float dt);   // 걸은 거리 kStepLen마다 발자국 소리
    float stepDist = 0, stillTime = 1;   // 발자국: 마지막 발자국 뒤 걸은 거리, 멈춰 있던 시간
    int   lastStep = -1;                 // 같은 발자국 소리가 연달아 나지 않게
    float ambientTimer = 12;             // 다음 미로 소리까지 남은 시간
    unsigned soundRng = 12345;           // 소리 고르기용 난수
    int   SoundRand(int n);              // 0 ~ n-1
    void  PlayNextRestore();             // 대기열의 다음 장면 재생, 없으면 게임으로 돌아간다
    Cinematic ending[2];                 // 엔딩 시네마틱: 0 = 혼자 탈출 (Story/ending1.txt), 1 = 열쇠로 미노타우르스를 풀어 줌 (Story/ending2.txt)
    int   endingNow = -1;                // 재생 중이거나 마지막으로 본 엔딩 (탈출 화면 문구)
    void  StartEnding(int i);            // 엔딩 시네마틱을 재생하고, 끝나면 FinishGame
    void  FinishGame();                  // 탈출 화면
    bool  AllDelivered() const;          // 유물 4개를 모두 전달했는가
    bool  CarriesRelic() const;          // 유물을 하나라도 들고 있는가
    Item  items[4] = {
        { 'L', "등불",             "Models/lamp.item",    0.60f, { 1.0f, 0.75f, 0.35f } },
        { 'H', "헤르메스의 신발",  "Models/hermes.item",  0.40f, { 0.95f, 0.85f, 0.55f } },
        { 'A', "아르고스의 눈",     "Models/argos.item",   0.50f, { 0.45f, 0.75f, 1.0f } },
        { 'T', "아리아드네의 실타래", "Models/ariadne.item", 0.50f, { 0.95f, 0.35f, 0.35f } },
    };
    // 감옥의 열쇠: 유물 4칸·복원 장면과 따로 관리하는 다섯 번째 물건 (지도의 K). carried = 들고 있음, delivered = 자물쇠를 엶
    Item  keyItem = { 'K', "감옥의 열쇠", "Models/key.item", 0.50f, { 0.85f, 0.60f, 0.30f } };
    ItemModel lockModel;                 // 창살에 걸린 자물쇠 (Models/lock.item)
    ItemModel minoModel;                 // 미노타우르스 전신 SOR (Models/study_minotaur_cloaked.item)
    MazeProps props;                     // 환경 소품: 막다른 길의 뼈·두개골, 모서리의 거미줄 (MazeProps.h)
    ShadowPuzzle puzzle;                 // K 칸의 그림자 퍼즐: 풀면 그 단상에 열쇠가 나타난다
    void  DrawLock() const;
    float minoX = 0, minoZ = 0, barsX = 0, barsZ = 0;   // 미노타우르스와 창살 위치
    bool  hasMinotaur = false, metMinotaur = false;
    float safeX = 0, safeZ = 0;          // 마지막으로 안전했던 위치 (구덩이에 떨어지면 여기로)
    bool  NearBars() const;
    void  KeepSafe();
    Mesh  pedestal;                      // 아이템 단상 (Models/pedestal.dat, 분할 4인 SOR)
    float time = 0, lastDt = 0;
    std::string message; float messageTime = 0;
    std::vector<std::pair<std::string, float>> messageQueue;   // 지금 메시지가 끝나면 차례로 띄울 메시지 (글, 초)
    bool keys[256] = {}, special[512] = {};
    bool mouseCentered = false;
    bool quit = false;
};
