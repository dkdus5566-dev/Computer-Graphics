#include "Game.h"
#ifndef NOMINMAX
#define NOMINMAX       // windows.h의 min/max 매크로가 std::min/std::max를 가리지 않게
#endif
#include <windows.h>   // CreateDirectoryA (저장 폴더)
#include "TextRender.h"
#include "Hud.h"
#include "Sound.h"
#include <GL/freeglut.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <iterator>
#include <cstdio>

// ───────────── 능력 등록 ─────────────
// 함수 안의 static은 처음 쓰일 때 만들어지므로, 다른 .cpp의 전역 변수 초기화(RegisterAbility 호출)보다
// 늦게 만들어질 걱정이 없다.
static std::vector<Ability>& Registry() { static std::vector<Ability> r; return r; }
bool RegisterAbility(const Ability& a) { Registry().push_back(a); return true; }
const std::vector<Ability>& RegisteredAbilities() { return Registry(); }

namespace {
const float kPickRange = 1.4f;       // 아이템을 주울 수 있는 거리
const float kSkipHold  = 1.0f;       // 시네마틱 건너뛰기: Space를 이만큼(초) 누르고 있으면 건너뛴다
const float kSkipShow  = 0.12f;      // 짧게 누를 때(다음 자막)는 원이 깜빡이지 않도록 이 시간 뒤부터 보인다
// 단상: pedestal.dat는 분할 4 SOR — 아래 모서리 반지름 0.44, 위 모서리 0.31(높이 0.89), 윗면 가운데가 솟은 낮은 피라미드 (높이 약 1)
const float kPedHeight = 0.85f;     // 게임에서의 단상 높이 (y 크기)
const float kPedScale = 1.06f;      // 가로 크기 → 아래 한 변의 절반 = 0.44 × 1.06 / √2 ≈ 0.33
const float kPedHalf = 0.44f * kPedScale / 1.41421356f;
const float kBarsRange = 2.4f;       // 창살 칸 중심에서 이 거리 안이면 미노타우르스와 대화·전달 (앞 칸 가운데 = 2.0)

// 글자 크기: 예전 GLUT 글꼴 이름을 그대로 크기 표시로 쓴다 (Noto Serif KR로 그린다, TextRender.h)
float SizeOf(void* font) { return font == GLUT_BITMAP_TIMES_ROMAN_24 ? 40.0f : font == GLUT_BITMAP_HELVETICA_12 ? 16.0f : 22.0f; }

// 지금 glColor 색으로 (x, y)에 글자를 그린다. 큰 제목(TIMES_ROMAN_24)은 굵게
void Text(float x, float y, const std::string& s, void* font = GLUT_BITMAP_HELVETICA_18)
{
    GLfloat c[4]; glGetFloatv(GL_CURRENT_COLOR, c);
    TextRender::Draw(s, std::max(x, 10.0f), y, SizeOf(font), c[0], c[1], c[2], c[3], 0, font == GLUT_BITMAP_TIMES_ROMAN_24);
}
float TextWidth(const std::string& s, void* font = GLUT_BITMAP_HELVETICA_18)
{
    return TextRender::Width(s, SizeOf(font), font == GLUT_BITMAP_TIMES_ROMAN_24);
}
// 여러 줄('\n')을 가운데 정렬로 위에서 아래로
void TextCentered(float w, float y, const std::string& s, void* font = GLUT_BITMAP_HELVETICA_18)
{
    size_t start = 0;
    while (start <= s.size()) {
        size_t end = s.find('\n', start); if (end == std::string::npos) end = s.size();
        std::string line = s.substr(start, end - start);
        Text((w - TextWidth(line, font)) / 2, y, line, font);
        y -= SizeOf(font) * 1.4f; start = end + 1;
    }
}
}

bool Game::Init()
{
    if (!maze.Load("Maps/maze.txt")) return false;
    maze.Build();
    for (Item& it : items) it.model.Load(it.file);   // 없으면 임시 구로 그린다
    keyItem.model.Load(keyItem.file);
    if (!puzzle.Setup(maze, &keyItem.model, kPedHeight)) printf("그림자 퍼즐 없음 (K 칸 주변에 벽·길이 맞지 않거나 열쇠 모델 없음) → 열쇠가 처음부터 단상 위에\n");
    lockModel.Load("Models/lock.item");              // 없으면 자물쇠 없이 그린다
    minoModel.Load("Models/study_minotaur_cloaked.item");   // 없으면 임시 모양으로 그린다
    props.Load(); props.Place(maze);                 // 환경 소품: 막다른 길의 뼈·두개골, 모서리의 거미줄
    ending[0].Load("Story/ending1.txt");             // 엔딩: 오프닝처럼 자막과 함께 (없으면 바로 탈출 화면)
    ending[1].Load("Story/ending2.txt");
    TextRender::Init();                              // Noto Serif KR (Fonts/)
    opening.Load("Story/opening.txt");               // 없으면 오프닝 없이 바로 시작
    {   // 유물 복원 장면: 오프닝처럼 그리되 2.2배 빠르게, 글자·회반죽 효과 없이 그림만 (없으면 장면 없이 진행)
        static const char* kFix[4] = { "Story/fix_lamp.txt", "Story/fix_hermes.txt", "Story/fix_argos.txt", "Story/fix_ariadne.txt" };   // items 순서
        for (int i = 0; i < 4; ++i) restore[i].Load(kFix[i], 2.2f, true);
    }
    if (!LoadMesh("Models/pedestal.dat", pedestal)) printf("단상 모델 없음: Models/pedestal.dat (단상 없이 진행)\n");
    LoadSettings();                                  // 감도·시야각·전체 화면·음량 (없으면 기본값)
    {   // 소리: 처음 재생할 때 끊기지 않게 미리 연다 (Sounds/)
        static const char* kPre[] = { "footstep1", "footstep2", "footstep3", "pickup1", "pickup2", "repair", "repair_lamp", "mino_talk",
                                      "eye_cast", "thread_cast", "dash", "escape" };
        for (const char* n : kPre) Sound::Preload(n);
    }
    Reset();
    OpenMenu(Screen::Title);
    return true;
}

void Game::Reset()
{
    maze.exitOpen = maze.hiddenOpen = maze.pitsPassable = false;
    maze.ResetFakeWalls();
    restoreQueue.clear(); restoreNow = -1;
    unlockQueue.clear(); unlockNow = -1;
    viewDistance = 4.5f;
    xray = false;
    metMinotaur = false;
    player = Player();
    ApplySettings();                     // 새 플레이어에도 설정한 감도·시야각
    int c, r;
    if (maze.Find('S', c, r)) {
        maze.CellCenter(c, r, player.x, player.z);
        // 시작할 때 막히지 않은 쪽을 바라본다 (동 → 남 → 서 → 북)
        const int dc[4] = { 1, 0, -1, 0 }, dr[4] = { 0, 1, 0, -1 }; const float yaw[4] = { 90, 180, 270, 0 };
        for (int k = 0; k < 4; ++k) if (!maze.IsSolid(c + dc[k], r + dr[k])) { player.yaw = yaw[k]; break; }
    }
    safeX = player.x; safeZ = player.z;
    hasMinotaur = maze.Find('M', c, r);
    if (hasMinotaur) maze.CellCenter(c, r, minoX, minoZ);
    if (maze.Find('B', c, r)) maze.CellCenter(c, r, barsX, barsZ); else { barsX = minoX; barsZ = minoZ; }
    for (Item& it : items) {
        it.onMap = maze.Find(it.letter, c, r);
        if (it.onMap) maze.CellCenter(c, r, it.x, it.z);
        it.carried = it.delivered = false;
        it.foundAt = -100;
    }
    // 열쇠: K 칸 그림자 퍼즐을 풀면 그 단상 위에 나타난다 (퍼즐을 놓을 수 없는 지도면 처음부터 단상 위에)
    puzzle.Reset();
    const bool hasKey = maze.Find('K', c, r);
    if (hasKey) maze.CellCenter(c, r, keyItem.x, keyItem.z);
    keyItem.onMap = hasKey && !puzzle.Ready();
    keyItem.carried = keyItem.delivered = false;
    keyItem.foundAt = -100;
    endingNow = -1;
    time = 0;
    message.clear(); messageQueue.clear();
}

World Game::MakeWorld(float dt) { return World{ *this, player, maze, viewDistance, xray, time, dt }; }

bool Game::NearBars() const { return hasMinotaur && std::hypot(player.x - barsX, player.z - barsZ) < kBarsRange; }

bool Game::ItemPosition(char item, float& x, float& z) const
{
    for (const Item& it : items) if (it.letter == item && it.onMap) { x = it.x; z = it.z; return true; }
    return false;
}
bool Game::IsCarried(char item) const   { for (const Item& it : items) if (it.letter == item) return it.carried; return false; }
bool Game::IsDelivered(char item) const { for (const Item& it : items) if (it.letter == item) return it.delivered; return false; }
bool Game::MinotaurPosition(float& x, float& z) const { x = minoX; z = minoZ; return hasMinotaur; }
bool Game::AllDelivered() const { return std::all_of(std::begin(items), std::end(items), [](const Item& it) { return it.delivered; }); }
bool Game::CarriesRelic() const { return std::any_of(std::begin(items), std::end(items), [](const Item& it) { return it.carried; }); }

// 실루엣: 조명을 끄고 안개를 "완전히 짙게"(시작 −2, 끝 −1 → 모든 픽셀이 안개 끝 너머) 켜면 모델 색과 상관없이
// 모든 픽셀이 안개색 한 가지가 된다. 깊이 검사를 꺼 벽 뒤에서도 보이고, 더하기 혼합(GL_ONE, GL_ONE)이라 색이 곧 밝기다
void Game::DrawSilhouette(char target, float r, float g, float b) const
{
    GLfloat fc[] = { r, g, b, 1 };
    glPushAttrib(GL_ENABLE_BIT | GL_FOG_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_LIGHTING_BIT | GL_CURRENT_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE);
    glEnable(GL_FOG); glFogi(GL_FOG_MODE, GL_LINEAR); glFogfv(GL_FOG_COLOR, fc); glFogf(GL_FOG_START, -2); glFogf(GL_FOG_END, -1);
    if (target == 'M') DrawMinotaur();
    else for (const Item& it : items) if (it.letter == target) DrawItem(it, false);
    glPopAttrib();
}
void Game::ShowMessage(const std::string& text, float seconds) { message = text; messageTime = seconds; }

namespace {
// 새 능력 안내 팝업의 본문: 무엇이 생겼는지 + 어떤 키로 무엇을 하는지 (유물 글자 L H A T)
std::string UnlockText(char letter)
{
    switch (letter) {
    case 'L': return "시야가 넓어졌습니다.\n어두운 통로에서도 훨씬 멀리 볼 수 있습니다.\n(누를 키 없이 바로 적용됩니다)";
    case 'H': return "발걸음이 빨라졌습니다.\n[Shift]  앞으로 빠르게 돌진합니다.\n가시 구덩이 앞에서 쓰면 건너편까지 넘어갈 수 있습니다.";
    case 'A': return "숨어 있던 가짜 벽이 미니맵에 드러나고, 지나갈 수 있습니다.\n[Q]  음파를 퍼뜨려 벽 너머의 유물과 미노타우르스를 비춥니다.";
    case 'T': return "미궁의 출구가 열렸습니다.\n[T]  출구까지 이어지는 빛나는 실을 켜고 끕니다.";
    default:  return "";
    }
}
}

// ───────────── 입력 ─────────────
void Game::KeyDown(unsigned char key)
{
    key = (unsigned char)std::tolower(key);
    keys[key] = true;
    if (screen == Screen::Title && key >= '0' && key <= '9') {   // 이스터에그: 시작 화면에서 0 9 2 6 → 개발자 모드
        cheatKeys = (cheatKeys + (char)key).substr(cheatKeys.size() >= 3 ? cheatKeys.size() - 3 : 0);   // 최근 4개만
        if (cheatKeys == "0926") { cheatKeys.clear(); DevStart(); }
        return;
    }
    if (screen != Screen::None) {            // 메뉴: W S 고르기, A D 값 바꾸기, Enter·Space·E 선택, Esc 뒤로
        MenuInput(key == 'w' ? -1 : key == 's' ? 1 : 0, key == 'a' ? -1 : key == 'd' ? 1 : 0,
                  key == 13 || key == ' ' || key == 'e', key == 27);
        return;
    }
    if (Cinematic* c = CurrentCinematic()) {  // 오프닝·엔딩: Space/Enter 다음 자막. 복원 장면은 짧게 눌러 넘기지 않는다. 모두 Space를 길게 누르면 건너뛰기
        if ((key == 13 || key == ' ') && state != State::Restore) c->Next();
        if (key == ' ') { skipHeld = true; skipHold = 0; }
        return;
    }
    if (state != State::Play) return;
    if (puzzle.Active()) {                   // 그림자 퍼즐 화면: E·Esc 돌아가기 (돌리기는 Update에서 키를 누르고 있는 동안)
        if (key == 'e' || key == 27) { puzzle.Leave(); mouseCentered = false; }
        return;
    }
    if (key == 27) { Pause(); return; }      // Esc: 일시정지 메뉴 (진행은 그대로)
    if (key == 'e') Interact();
    World w = MakeWorld(0);
    for (const Ability& a : RegisteredAbilities()) if (a.onKey && IsDelivered(a.item)) a.onKey(w, key);
}

void Game::KeyUp(unsigned char key)
{
    keys[(unsigned char)std::tolower(key)] = false;
    if (key == ' ') { skipHeld = false; skipHold = 0; }   // 1초 전에 떼면 건너뛰지 않는다
}

Cinematic* Game::CurrentCinematic()
{
    if (screen != Screen::None) return nullptr;
    if (state == State::Prologue) return &opening;
    if (state == State::Restore && restoreNow >= 0) return &restore[restoreNow];
    if (state == State::Ending && endingNow >= 0) return &ending[endingNow];
    return nullptr;
}

void Game::SpecialDown(int key)
{
    if (key >= 0 && key < 512) special[key] = true;
    if (screen != Screen::None) {            // 메뉴: ↑ ↓ 고르기, ← → 값 바꾸기
        MenuInput(key == GLUT_KEY_UP ? -1 : key == GLUT_KEY_DOWN ? 1 : 0,
                  key == GLUT_KEY_LEFT ? -1 : key == GLUT_KEY_RIGHT ? 1 : 0, false, false);
        return;
    }
    if (state != State::Play) return;
    if (key == GLUT_KEY_F5) { SaveGame(); return; }
    if (key == GLUT_KEY_F9) {                // 불러오기는 지금 진행을 버리므로 먼저 묻는다
        if (!HasSave()) { ShowMessage("저장된 게임이 없습니다."); return; }
        Pause();
        Ask("저장한 곳에서 다시 시작할까요?\n지금 진행 중 저장하지 않은 부분은 사라집니다.", [this] { if (!LoadGame()) Resume(); }, Screen::None, 0);
        return;
    }
    if (puzzle.Active()) return;             // 퍼즐 화면에서는 능력(대쉬 등)을 쓰지 않는다
    World w = MakeWorld(0);
    for (const Ability& a : RegisteredAbilities()) if (a.onSpecial && IsDelivered(a.item)) a.onSpecial(w, key);
}

void Game::SpecialUp(int key) { if (key >= 0 && key < 512) special[key] = false; }

// 마우스 시점: 커서를 화면 가운데로 되돌리면서, 가운데에서 움직인 만큼 회전한다
void Game::MouseMove(int x, int y, int w, int h)
{
    if (screen != Screen::None) {            // 메뉴: 가리킨 항목을 고른다 (GLUT y는 위가 0 → 아래가 0으로 바꿈)
        const int i = Menu::HitTest(menuLayout, (float)x, (float)(h - y));
        const std::vector<MenuItem> list = MenuItems();
        if (i >= 0 && i < (int)list.size() && list[i].entry.enabled) selected = i;
        return;
    }
    if (state != State::Play) return;
    if (puzzle.Active()) { mouseCentered = false; return; }   // 퍼즐 화면은 시점 고정
    const int cx = w / 2, cy = h / 2;
    if (!mouseCentered) { mouseCentered = true; glutWarpPointer(cx, cy); return; }
    const int dx = x - cx, dy = y - cy;
    if (dx == 0 && dy == 0) return;
    player.yaw += dx * player.mouseSensitivity;
    player.pitch = std::clamp(player.pitch - (settings.invertY ? -dy : dy) * player.mouseSensitivity, -60.0f, 60.0f);
    glutWarpPointer(cx, cy);
}

void Game::MouseButton(int button, int st, int x, int y, int, int h)
{
    if (screen == Screen::None || button != GLUT_LEFT_BUTTON || st != GLUT_DOWN) return;
    const int i = Menu::HitTest(menuLayout, (float)x, (float)(h - y));
    const std::vector<MenuItem> list = MenuItems();
    if (i < 0 || i >= (int)list.size() || !list[i].entry.enabled) return;
    selected = i;
    // 설정 항목: 값 왼쪽 화살표 쪽을 누르면 −, 오른쪽이면 +, 이름을 누르면 Enter와 같다 (값 위치는 Menu::Draw가 알려 준다)
    const float vx = menuLayout.valueX;
    if (list[i].entry.value.empty() || x < vx - menuLayout.arrowDx * 1.15f) Activate(list[i].act, 0);
    else Activate(list[i].act, x < vx ? -1 : 1);
}

// ───────────── 메뉴 ─────────────
// 시작 화면·일시정지·설정·확인창·탈출 화면이 같은 방식으로 움직인다: 항목 목록(MenuItems) → 고르기 → Activate.
// 진행을 잃는 선택(불러오기, 시작 화면으로, 종료)은 확인창을 거치고, 확인창의 기본 선택은 "아니오"다.
std::vector<Game::MenuItem> Game::MenuItems() const
{
    auto E = [](Act a, const char* label, std::string value = "", bool enabled = true) { return MenuItem{ a, Menu::Entry{ label, value, enabled } }; };
    switch (screen) {
    case Screen::Title: {
        std::vector<MenuItem> v{ E(Act::NewGame, "새로 시작") };
        if (HasSave()) v.push_back(E(Act::Continue, "이어하기"));
        v.push_back(E(Act::Settings, "설정"));
        v.push_back(E(Act::Quit, "게임 종료"));
        return v;
    }
    case Screen::Pause:
        return { E(Act::Resume, "계속하기"), E(Act::Save, "저장하기"), E(Act::Load, "불러오기", "", HasSave()),
                 E(Act::Settings, "설정"), E(Act::ToTitle, "시작 화면으로"), E(Act::Quit, "게임 종료") };
    case Screen::Settings:
        return { E(Act::Sensitivity, "마우스 감도", std::to_string(settings.sensitivity)),
                 E(Act::InvertY, "마우스 상하 반전", settings.invertY ? "켬" : "끔"),
                 E(Act::Fov, "시야각", std::to_string(settings.fov) + "°"),
                 E(Act::Fullscreen, "전체 화면", settings.fullscreen ? "켬" : "끔"),
                 E(Act::HeadBob, "화면 흔들림", settings.headBob ? "켬" : "끔"),
                 E(Act::SfxVolume, "효과음 크기", std::to_string(settings.sfxVolume)),
                 E(Act::MusicVolume, "배경음 크기", std::to_string(settings.musicVolume)),
                 E(Act::Back, "돌아가기") };
    case Screen::Confirm:
        return { E(Act::Yes, "예"), E(Act::No, "아니오") };
    case Screen::Clear:
        return { E(Act::ToTitle, "시작 화면으로"), E(Act::Quit, "게임 종료") };
    case Screen::Unlock:
        return { E(Act::UnlockOk, "확인") };
    default:
        return {};
    }
}

void Game::OpenMenu(Screen s, int sel)
{
    screen = s; selected = sel; menuNote.clear();
    const std::vector<MenuItem> list = MenuItems();             // 고를 수 없는 항목이면 다음 항목으로
    for (int k = 0; k < (int)list.size(); ++k) {
        if (selected >= 0 && selected < (int)list.size() && list[selected].entry.enabled) break;
        selected = (selected + 1) % (int)list.size();
    }
}

void Game::MenuInput(int up, int side, bool activate, bool back)
{
    if (back) {                              // Esc: 한 단계 뒤로. 아무것도 잃지 않는 쪽으로만 간다
        if (screen == Screen::Pause) Resume();
        else if (screen == Screen::Settings) OpenMenu(settingsBack, settingsBackSel);
        else if (screen == Screen::Confirm) Activate(Act::No, 0);
        else if (screen == Screen::Title) Activate(Act::Quit, 0);   // 종료할지 묻는다
        else if (screen == Screen::Unlock) Activate(Act::UnlockOk, 0);   // 능력 안내 팝업: Esc도 확인과 같다
        return;
    }
    const std::vector<MenuItem> list = MenuItems();
    const int n = (int)list.size();
    if (n == 0) return;
    if (up) {
        int s = selected;
        for (int k = 0; k < n; ++k) { s = (s + up + n) % n; if (list[s].entry.enabled) break; }
        selected = s;
        return;
    }
    if (selected < 0 || selected >= n || !list[selected].entry.enabled) return;
    if (side && !list[selected].entry.value.empty()) Activate(list[selected].act, side);
    else if (activate) Activate(list[selected].act, 0);
}

void Game::Activate(Act a, int side)
{
    const bool playing = state == State::Play;
    switch (a) {
    case Act::NewGame:
        screen = Screen::None;
        if (opening.Loaded()) { state = State::Prologue; skipHeld = false; skipHold = 0; opening.Start(); }
        else BeginPlay();
        break;
    case Act::Continue: if (!LoadGame()) menuNote = "저장된 게임을 읽지 못했습니다."; break;
    case Act::Resume:   Resume(); break;
    case Act::Save:     menuNote = SaveGame() ? "저장했습니다." : "저장하지 못했습니다."; break;
    case Act::Load:
        Ask("저장한 곳에서 다시 시작할까요?\n지금 진행 중 저장하지 않은 부분은 사라집니다.", [this] { if (!LoadGame()) Resume(); }, screen, selected);
        break;
    case Act::Settings: settingsBack = screen; settingsBackSel = selected; OpenMenu(Screen::Settings); break;
    case Act::ToTitle:
        if (playing) Ask("시작 화면으로 돌아갈까요?\n저장하지 않은 진행은 사라집니다.", [this] { ToTitle(); }, screen, selected);
        else ToTitle();
        break;
    case Act::Quit:
        Ask(playing ? "게임을 종료할까요?\n저장하지 않은 진행은 사라집니다." : "게임을 종료할까요?", [this] { quit = true; }, screen, selected);
        break;
    // 설정: ← → 로 바꾸고, Enter는 다음 값으로 (끝에서 처음으로)
    case Act::Sensitivity: {
        int v = settings.sensitivity + (side ? side : 1);
        if (!side && v > 10) v = 1;
        settings.sensitivity = std::clamp(v, 1, 10);
        break;
    }
    case Act::Fov: {
        int v = settings.fov + 5 * (side ? side : 1);
        if (!side && v > 90) v = 60;
        settings.fov = std::clamp(v, 60, 90);
        break;
    }
    case Act::InvertY:    settings.invertY = !settings.invertY; break;
    case Act::Fullscreen: settings.fullscreen = !settings.fullscreen; break;
    case Act::HeadBob:    settings.headBob = !settings.headBob; break;
    case Act::SfxVolume: case Act::MusicVolume: {   // 0~10, Enter는 다음 값 (10 다음은 0)
        int& vol = a == Act::SfxVolume ? settings.sfxVolume : settings.musicVolume;
        int v = vol + (side ? side : 1);
        if (!side && v > 10) v = 0;
        vol = std::clamp(v, 0, 10);
        break;
    }
    case Act::Back:       OpenMenu(settingsBack, settingsBackSel); break;
    case Act::Yes: {
        std::function<void()> f = askYes; askYes = nullptr;
        screen = Screen::None;
        if (f) f();
        break;
    }
    case Act::No:
        askYes = nullptr;
        if (askBack == Screen::None) Resume(); else OpenMenu(askBack, askBackSel);
        break;
    case Act::UnlockOk:                             // 다음 유물 팝업, 없으면 게임으로 (연 직후 0.6초는 무시)
        if (glutGet(GLUT_ELAPSED_TIME) - unlockShownMs >= 600) ShowNextUnlock();
        break;
    }
    if (a == Act::Sensitivity || a == Act::Fov || a == Act::InvertY || a == Act::Fullscreen || a == Act::HeadBob
        || a == Act::SfxVolume || a == Act::MusicVolume) { ApplySettings(); SaveSettings(); }
}

void Game::Ask(const std::string& text, std::function<void()> yes, Screen back, int backSelected)
{
    askText = text; askYes = std::move(yes); askBack = back; askBackSel = backSelected;
    OpenMenu(Screen::Confirm, 1);            // 기본 선택: 아니오
}

void Game::Pause()
{
    OpenMenu(Screen::Pause);
    glutSetCursor(GLUT_CURSOR_LEFT_ARROW);
}

void Game::Resume()
{
    screen = Screen::None;
    mouseCentered = false;                   // 커서를 가운데로 옮긴 뒤부터 시점 회전 (메뉴에서 움직인 만큼 튀지 않게)
    glutSetCursor(GLUT_CURSOR_NONE);
}

void Game::ToTitle()
{
    state = State::Title;
    OpenMenu(Screen::Title);
    glutSetCursor(GLUT_CURSOR_LEFT_ARROW);
}

// 메뉴 그리기: 일시정지·플레이 중 설정·확인창은 멈춘 게임 화면을 어둡게 깔고 그 위에 패널
void Game::DrawMenu(int w, int h)
{
    if (screen == Screen::None) return;
    std::vector<Menu::Entry> entries;
    for (const MenuItem& m : MenuItems()) entries.push_back(m.entry);
    const std::string nav = "↑ ↓ 고르기   ·   Enter 선택";
    std::string title, body = menuNote, footer;
    float cy = -1;
    Menu::Style style;
    if (state == State::Play) Menu::Dim(w, h, 0.55f);
    switch (screen) {
    case Screen::Title:    footer = nav + "   ·   Esc 종료"; cy = h * 0.355f; style = Menu::Style::Large(); break;
    case Screen::Pause:    title = "일시정지"; footer = nav + "   ·   Esc 계속하기"; break;
    case Screen::Settings: title = "설정"; footer = "↑ ↓ 고르기   ·   ← → 값 바꾸기   ·   Esc 돌아가기"; break;
    case Screen::Confirm:  title = "확인"; body = askText; footer = "← → 또는 ↑ ↓ 고르기   ·   Enter 선택   ·   Esc 아니오"; break;
    case Screen::Clear:    title = "미궁을 탈출했습니다!"; footer = nav;
                           body = endingNow == 1 ? "미노타우르스와 함께 미궁 밖으로 나왔습니다." : "빛나는 실을 따라 마침내 미궁 밖으로 나왔습니다."; break;
    case Screen::Unlock:
        if (unlockNow >= 0) { title = std::string("새 능력 · ") + items[unlockNow].name; body = UnlockText(items[unlockNow].letter); }
        footer = "Enter 또는 클릭  확인"; break;
    default: break;
    }
    menuLayout = Menu::Draw(w, h, title, body, entries, selected, footer, cy, style);
}

void Game::Interact()
{
    // 1) 창살 앞: 처음에는 대화, 그다음부터 들고 있는 아이템을 모두 전달 → 고쳐 받고 능력 해금
    if (NearBars()) {
        if (!metMinotaur) {
            metMinotaur = true;
            Sound::Play("mino_talk", 0.9f);
            ShowMessage("“겁낼 것 없다. 나도 이 미궁에 갇힌 몸이야.\n"
                        "미궁 어딘가에 망가진 유물들이 있다. 찾아오면 내가 고쳐 주마.\n"
                        "유물의 힘을 되찾으면, 막혀 있던 길도 지나갈 수 있을 게다.”", 7.0f);
            return;
        }
        bool any = false;
        World w = MakeWorld(0);
        for (Item& it : items) {
            if (!it.carried) continue;
            it.carried = false; it.delivered = true; any = true;
            if (restore[&it - items].Loaded()) restoreQueue.push_back((int)(&it - items));   // 복원 장면 예약
            if (it.letter == 'T') maze.exitOpen = true;
            for (const Ability& a : RegisteredAbilities()) if (a.item == it.letter && a.onUnlock) a.onUnlock(w);
            // 안내는 유물마다 팝업 하나: 무엇이 생겼고 어떤 키로 쓰는지 (복원 장면이 끝난 뒤, 확인을 누르면 다음 팝업)
            unlockQueue.push_back((int)(&it - items));
        }
        if (any) {   // 능력 코드가 띄운 메시지는 지우고, 팝업으로 안내한다
            message.clear(); messageTime = 0;
            Sound::Play("repair");                                                   // 수리 소리 (복원 장면과 함께)
            if (!restoreQueue.empty() && restoreQueue.front() == 0) Sound::Play("repair_lamp", 0.8f);   // 등불(items[0])이면 함께
        }
        else if (keyItem.carried) {     // 열쇠: 유물을 모두 되찾은 뒤에만 자물쇠를 연다 → 엔딩 2 (함께 찾은 자유)
            if (AllDelivered()) { keyItem.carried = false; keyItem.delivered = true; StartEnding(1); return; }
            ShowMessage("“그것은… 이 감옥의 열쇠로구나.\n허나 아직 되찾지 못한 유물이 남아 있다. 유물을 모두 되찾아 오너라.”", 5.0f);
        }
        else ShowMessage("“유물을 찾거든 내게 가져오너라. 다시 쓸 수 있게 고쳐 주마.”");
        if (!restoreQueue.empty()) PlayNextRestore();   // 수리 장면을 보여 준 뒤 능력 팝업 → 게임으로
        else if (!unlockQueue.empty()) ShowNextUnlock();   // 복원 장면 파일이 없으면 바로 팝업
        return;
    }
    // 2) 가까운 아이템 줍기
    for (Item& it : items) {
        if (!it.onMap || it.carried || it.delivered) continue;
        if (std::hypot(player.x - it.x, player.z - it.z) < kPickRange) {
            it.carried = true;
            it.foundAt = time;
            ShowMessage(std::string("유물 발견 · ") + it.name + "\n창살 앞으로 돌아가 미노타우르스에게 건네세요.");
            Sound::Play(SoundRand(2) ? "pickup2" : "pickup1");
            return;
        }
    }
    if (puzzle.Ready() && !puzzle.Solved() && std::hypot(player.x - puzzle.x, player.z - puzzle.z) < kPickRange) {
        puzzle.Enter();                      // 그림자 퍼즐 화면으로
        message.clear(); messageTime = 0;
        return;
    }
    if (keyItem.onMap && !keyItem.carried && !keyItem.delivered && std::hypot(player.x - keyItem.x, player.z - keyItem.z) < kPickRange) {
        keyItem.carried = true;
        keyItem.foundAt = time;
        ShowMessage("감옥의 열쇠 발견\n창살 앞으로 돌아가 자물쇠를 여세요.");
        Sound::Play(SoundRand(2) ? "pickup2" : "pickup1");
    }
}

// ───────────── 갱신 ─────────────
void Game::BeginPlay()
{
    Reset();
    cheatKeys.clear();
    state = State::Play;
    screen = Screen::None;
    mouseCentered = false;
    glutSetCursor(GLUT_CURSOR_NONE);
}

// 유물 복원 장면: 대기열에서 하나씩 꺼내 재생하고, 다 끝나면 게임으로 돌아간다
void Game::PlayNextRestore()
{
    if (restoreQueue.empty()) {
        restoreNow = -1;
        state = State::Play;
        mouseCentered = false;               // 장면 동안 움직인 마우스로 시점이 튀지 않게
        ShowNextUnlock();                    // 복원 장면이 다 끝나면 새 능력 안내 팝업
        return;
    }
    restoreNow = restoreQueue.front();
    restoreQueue.erase(restoreQueue.begin());
    restore[restoreNow].Start();
    state = State::Restore;
    skipHeld = false; skipHold = 0;          // 앞 장면을 건너뛸 때 누른 Space가 다음 장면까지 건너뛰지 않게
}

// 새 능력 안내 팝업: 대기열에서 하나씩 연다 (메뉴처럼 게임이 멈춘다). 확인을 누르면 다음 팝업, 더 없으면 게임으로
void Game::ShowNextUnlock()
{
    if (unlockQueue.empty()) {
        unlockNow = -1;
        if (screen == Screen::Unlock) Resume();
        return;
    }
    unlockNow = unlockQueue.front();
    unlockQueue.erase(unlockQueue.begin());
    OpenMenu(Screen::Unlock);
    unlockShownMs = glutGet(GLUT_ELAPSED_TIME);
    glutSetCursor(GLUT_CURSOR_LEFT_ARROW);   // 확인 버튼을 마우스로도 누를 수 있게
}

// 엔딩: 0 = 열쇠를 쓰지 않고 출구로 나감 (홀로 찾은 자유), 1 = 열쇠로 자물쇠를 엶 (함께 찾은 자유).
// 오프닝과 같은 속도로 자막과 함께 재생하고, 끝나면(또는 Space 길게 눌러 건너뛰면) 탈출 화면
void Game::StartEnding(int i)
{
    endingNow = i;
    Sound::Play("escape");
    message.clear(); messageTime = 0; messageQueue.clear();
    if (!ending[i].Loaded()) { FinishGame(); return; }
    ending[i].Start();
    state = State::Ending;
    skipHeld = false; skipHold = 0;
}

void Game::FinishGame()
{
    state = State::Clear;
    OpenMenu(Screen::Clear);
    glutSetCursor(GLUT_CURSOR_LEFT_ARROW);
}

// 개발자 모드 (시작 화면에서 0926): 오프닝을 건너뛰고 처음 위치에서 새로 시작하되, 유물 4개를 모두 든 채로.
// 창살 앞에서 E로 직접 전달해야 능력이 생긴다 (전달·능력 흐름을 빨리 시험하려는 용도). 미노타우르스와의 첫 대화도 그대로 남긴다
void Game::DevStart()
{
    BeginPlay();
    for (Item& it : items) { it.carried = true; it.delivered = false; it.foundAt = time; }
    keyItem.carried = true; keyItem.foundAt = time;
    puzzle.SetSolved(); keyItem.onMap = true;   // 퍼즐은 풀린 것으로
    ShowMessage("개발자 모드 · 유물 4개와 열쇠를 들고 시작합니다.\n창살 앞에서 미노타우르스에게 건네면 능력이 생기고, 한 번 더 E를 누르면 자물쇠를 엽니다.", 6.0f);
}

// ───────────── 소리 ─────────────
int Game::SoundRand(int n) { soundRng = soundRng * 1664525u + 1013904223u; return (int)((soundRng >> 8) % (unsigned)n); }

// 배경: 미로 안(플레이·복원 장면)에서는 바람 소리를 작게 계속, 플레이 중에는 20~40초마다 미로 소리 하나를 무작위로.
// 미노타우르스 숨소리는 가까울수록 크게 (약 8 거리 밖에서는 꺼짐). 메뉴가 열려 있으면 숨소리·실 소리는 끈다
void Game::UpdateAudio(float dt)
{
    const bool inMaze = state == State::Play || state == State::Restore;
    const bool playing = state == State::Play && screen == Screen::None;
    if (inMaze) Sound::Loop("amb_wind", 0.35f, true); else Sound::StopLoop("amb_wind");
    // 스토리 배경음악: 오프닝 동안 bgm_ancient_history, 엔딩과 탈출 화면 동안 bgm_adventure (배경음 크기 설정을 따른다)
    if (state == State::Prologue) Sound::Loop("bgm_ancient_history", 0.6f, true); else Sound::StopLoop("bgm_ancient_history");
    if (state == State::Ending || state == State::Clear) Sound::Loop("bgm_adventure", 0.6f, true); else Sound::StopLoop("bgm_adventure");
    float breath = 0;
    if (playing && hasMinotaur) breath = 0.85f * std::clamp(1.0f - (std::hypot(player.x - minoX, player.z - minoZ) - 2.0f) / 6.0f, 0.0f, 1.0f);
    if (breath > 0.02f) Sound::Loop("mino_breath", breath); else Sound::StopLoop("mino_breath");
    if (!playing) Sound::StopLoop("thread_loop");        // 실 소리는 실타래 능력(AriadneThread.cpp)이 켠다
    if (!playing) return;
    if ((ambientTimer -= dt) <= 0) {
        static const char* kAmb[] = { "amb_eerie", "amb_maze", "amb_stone1", "amb_stone2", "amb_dust", "amb_drip1", "amb_drip2", "amb_music" };
        const int i = SoundRand(8);
        const bool drip = (i == 5 || i == 6);   // 물방울은 다른 미로 소리의 40%
        Sound::Play(kAmb[i], i == 7 ? 0.5f : drip ? 0.28f : 0.7f, true);
        ambientTimer = 20 + SoundRand(21) + (i == 7 ? 100.0f : 0.0f);   // 배경음악(113초)이면 끝날 때까지 기다린다
    }
}

// 발자국: 실제로 걸은 거리 kStepLen(헤드 밥 한 걸음과 같은 1.1)마다 한 번, 세 소리 중 직전과 다른 것.
// 멈췄다가 걷기 시작하면 곧 첫 발자국이 나게 하고, 대쉬처럼 아주 빠른 이동은 발소리를 내지 않는다
void Game::StepSounds(float dist, float dt)
{
    const float kStepLen = 1.1f;
    if (dist < 1e-4f) { if ((stillTime += dt) > 0.25f) stepDist = kStepLen * 0.7f; return; }
    stillTime = 0;
    if (dt > 0 && dist / dt > 7.0f) return;
    if ((stepDist += dist) < kStepLen) return;
    stepDist -= kStepLen;
    int i = SoundRand(3);
    if (i == lastStep) i = (i + 1 + SoundRand(2)) % 3;
    lastStep = i;
    static const char* kStep[3] = { "footstep1", "footstep2", "footstep3" };
    Sound::Play(kStep[i], 0.3f);                         // 발소리는 다른 효과음보다 작게
}

void Game::Update(float dt)
{
    lastDt = dt;
    UpdateAudio(dt);
    if (Cinematic* c = CurrentCinematic()) {  // Space를 kSkipHold초 누르고 있으면 건너뛰기 (한 번만)
        if (skipHeld && (skipHold += dt) >= kSkipHold) { c->Skip(); skipHeld = false; skipHold = 0; }
    }
    if (state == State::Prologue) {
        opening.Update(dt);
        if (!opening.Running()) BeginPlay();
        return;
    }
    if (state == State::Restore) {
        restore[restoreNow].Update(dt);
        if (!restore[restoreNow].Running()) PlayNextRestore();
        return;
    }
    if (state == State::Ending) {
        ending[endingNow].Update(dt);
        if (!ending[endingNow].Running()) FinishGame();
        return;
    }
    if (state != State::Play || screen != Screen::None) { lastDt = 0; return; }   // 메뉴가 열려 있으면 시간·능력·메시지 모두 멈춘다
    if (messageTime > 0) messageTime -= dt;
    if (messageTime <= 0 && !messageQueue.empty()) {     // 메시지가 끝나면 대기열의 다음 메시지
        ShowMessage(messageQueue.front().first, messageQueue.front().second);
        messageQueue.erase(messageQueue.begin());
    }
    time += dt;
    const float startX = player.x, startZ = player.z;   // 헤드 밥: 이번 프레임에 실제로 움직인 거리를 잰다
    maze.hiddenOpen = IsDelivered('A');                  // 아르고스의 눈을 전달한 뒤로는 가짜 벽을 지나갈 수 있다

    // 그림자 퍼즐: 퍼즐 화면이면 A D·← → 좌우로 돌리기, W S·↑ ↓ 앞뒤로 기울이기 (플레이어는 움직이지 않는다)
    const bool inPuzzle = puzzle.Active();
    {
        const int turn = inPuzzle ? (int)(keys['d'] || special[GLUT_KEY_RIGHT]) - (int)(keys['a'] || special[GLUT_KEY_LEFT]) : 0;
        const int tilt = inPuzzle ? (int)(keys['w'] || special[GLUT_KEY_UP]) - (int)(keys['s'] || special[GLUT_KEY_DOWN]) : 0;
        switch (puzzle.Update(dt, turn, tilt)) {
        case ShadowPuzzle::Event::Solved: Sound::Play("repair"); break;   // 그림자가 열쇠 모양 → 조각이 모이기 시작
        case ShadowPuzzle::Event::Merged:                                 // 다 모임 → 진짜 열쇠가 단상 위에, 게임 화면으로
            keyItem.onMap = true; keyItem.foundAt = time; mouseCentered = false;
            ShowMessage("흩어져 있던 조각들이 하나로 모여 감옥의 열쇠가 되었다.", 4.0f);
            break;
        default: break;
        }
    }

    // 회전: ← →
    if (!inPuzzle && special[GLUT_KEY_LEFT])  player.yaw -= player.turnSpeed * dt;
    if (!inPuzzle && special[GLUT_KEY_RIGHT]) player.yaw += player.turnSpeed * dt;

    // 이동: W S / ↑ ↓ 앞뒤, A D 옆걸음. 앞쪽 벡터 f = (sin yaw, −cos yaw), 오른쪽 = (cos yaw, sin yaw)
    float f = 0, s = 0;
    if (keys['w'] || special[GLUT_KEY_UP])   f += 1;
    if (keys['s'] || special[GLUT_KEY_DOWN]) f -= 1;
    if (keys['d']) s += 1;
    if (keys['a']) s -= 1;
    if ((f != 0 || s != 0) && !inPuzzle) {
        float fx, fz; player.Forward(fx, fz);
        float mx = fx * f - fz * s, mz = fz * f + fx * s;
        const float len = std::sqrt(mx * mx + mz * mz);
        const float step = player.speed * player.speedMultiplier * dt / len;
        player.Move(maze, mx * step, mz * step);
    }

    World w = MakeWorld(dt);
    for (const Ability& a : RegisteredAbilities()) if (a.update && IsDelivered(a.item)) a.update(w);
    UpdateFakeWalls(dt);
    PushOutOfPedestals();
    // 걷기와 능력(대쉬) 이동을 합친 거리. 단상에 밀려 되돌아간 만큼은 빼고(밀어 넣은 뒤라 제자리면 0),
    // 아래 KeepSafe의 순간 되돌림은 걸음이 아니므로 넣지 않는다
    const float moved = std::hypot(player.x - startX, player.z - startZ);
    player.UpdateBob(moved, dt);
    StepSounds(moved, dt);
    KeepSafe();

    // 출구 칸에 들어가면 탈출
    int c, r, pc, pr;
    maze.CellOf(player.x, player.z, pc, pr);
    if (maze.exitOpen && maze.Find('X', c, r) && c == pc && r == pr) StartEnding(0);   // 열쇠를 쓰지 않고 나가면 엔딩 1
}

// 가짜 벽: 몸(원)이 칸 상자에 닿으면 사라지기 시작해 kFakeFade초 동안 투명해지고, 다 사라지면 다시 생기지 않는다
void Game::UpdateFakeWalls(float dt)
{
    if (!maze.hiddenOpen) return;
    const float kFakeFade = 1.2f;
    for (int r = 0; r < maze.Rows(); ++r)
        for (int c = 0; c < maze.Cols(); ++c) {
            if (maze.At(c, r) != '%') continue;
            float a = maze.FakeAlpha(c, r);
            if (a >= 1.0f) {
                // 원과 칸 상자가 겹치는가: 상자 안에서 원 중심에 가장 가까운 점까지 거리 < 반지름
                const float x0 = c * maze.cell, z0 = r * maze.cell;
                const float nx = std::clamp(player.x, x0, x0 + maze.cell), nz = std::clamp(player.z, z0, z0 + maze.cell);
                if (std::hypot(player.x - nx, player.z - nz) < player.radius + 0.02f) maze.SetFakeAlpha(c, r, 0.999f);
            } else if (a > 0.0f) {
                maze.SetFakeAlpha(c, r, a - dt / kFakeFade);
            }
        }
}

// 대쉬가 구덩이 위에서 끝나 '지나갈 수 없는 칸'과 겹치면,
// 마지막으로 안전했던 위치로 되돌린다. 안전한 위치는 투시·대쉬가 없어도 서 있을 수 있는 곳만 기억한다.
void Game::KeepSafe()
{
    const bool hidden = maze.hiddenOpen, pits = maze.pitsPassable;
    maze.hiddenOpen = maze.pitsPassable = false;
    const bool strictOk = !maze.Collides(player.x, player.z, player.radius);
    maze.hiddenOpen = hidden; maze.pitsPassable = pits;
    if (strictOk) { safeX = player.x; safeZ = player.z; return; }
    if (maze.Collides(player.x, player.z, player.radius)) {
        ShowMessage(maze.InPit(player.x, player.z) ? "발밑에 가시가 솟아 뒤로 물러났습니다." : "지나갈 수 없는 곳이라 안전한 곳으로 물러났습니다.");
        player.x = safeX; player.z = safeZ;
    }
}

// ───────────── 그리기 ─────────────
void Game::DrawItem(const Item& it, bool transparent) const
{
    if (!it.onMap || it.carried || it.delivered) return;
    glPushMatrix();
    // 떠 있으면서 천천히 돈다 → "주울 수 있는 물건" 표시
    glTranslatef(it.x, kPedHeight + 0.05f + 0.03f * std::sin(time * 2.0f + it.x), it.z);   // 단상 바로 위에 살짝 떠 있다 (0.02~0.08)
    glRotatef(time * 40.0f, 0, 1, 0);
    if (it.model.Loaded()) {
        // 조립 모델의 높이를 it.height로 맞추고, 바닥 중심이 원점에 오게 옮긴다
        const Vec3& a = it.model.boundsMin; const Vec3& b = it.model.boundsMax;
        const float k = it.height / std::max(b.y - a.y, 1e-4f);
        glScalef(k, k, k);
        glTranslatef(-(a.x + b.x) / 2, -a.y, -(a.z + b.z) / 2);
        if (transparent) it.model.DrawTransparent(); else it.model.DrawOpaque();
    } else if (!transparent) {
        // 모델이 아직 없으면 임시 구
        GLfloat e[] = { it.color[0] * 0.5f, it.color[1] * 0.5f, it.color[2] * 0.5f, 1 }, zero[] = { 0, 0, 0, 1 };
        glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, e);
        glColor3fv(it.color);
        glTranslatef(0, 0.25f, 0);
        glutSolidSphere(0.22, 24, 16);
        glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, zero);
    }
    glPopMatrix();
}

// 단상: 분할 4인 SOR이라 정점 법선을 그대로 쓰면 모서리가 둥글게 보인다.
// 각진 돌기둥처럼 보이도록 삼각형마다 면 법선(두 변의 외적)을 계산해 쓴다 (flat shading).
void Game::DrawPedestal(float x, float z) const
{
    if (pedestal.Empty()) return;
    glPushMatrix();
    glTranslatef(x, 0, z);
    glRotatef(45, 0, 1, 0);                        // 분할 4의 첫 꼭짓점이 +x에 있으므로 45° 돌려 면을 벽과 나란히
    glScalef(kPedScale, kPedHeight, kPedScale);
    GLfloat sp[] = { 0.25f, 0.24f, 0.22f, 1 }, zero[] = { 0, 0, 0, 1 };
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, sp); glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 20);
    // 돌 텍스처: .dat에는 텍스처 좌표가 없으므로, 면의 방향에 따라 정점 위치를 평면에 투영해 좌표로 쓴다 (박스 매핑)
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, maze.StoneTexture());
    glBegin(GL_TRIANGLES);
    for (const Face& f : pedestal.faces) {
        const Vec3& a = pedestal.vertices[f.v[0]]; const Vec3& b = pedestal.vertices[f.v[1]]; const Vec3& c = pedestal.vertices[f.v[2]];
        const Vec3 n = Normalize(Cross(b - a, c - a));
        if (n.y > 0.9f) glColor3f(1.0f, 0.95f, 0.85f); else glColor3f(0.92f, 0.85f, 0.74f);   // 윗면은 조금 밝게
        glNormal3f(n.x, n.y, n.z);
        for (const Vec3* v : { &a, &b, &c }) {
            if (std::fabs(n.y) > 0.9f)                 glTexCoord2f(v->x * 0.8f, v->z * 0.8f);   // 윗면·아랫면: xz 평면
            else if (std::fabs(n.x) > std::fabs(n.z))  glTexCoord2f(v->z * 0.8f, v->y * 0.8f);   // x를 향한 옆면: zy 평면
            else                                       glTexCoord2f(v->x * 0.8f, v->y * 0.8f);   // z를 향한 옆면: xy 평면
            glVertex3f(v->x, v->y, v->z);
        }
    }
    glEnd();
    glDisable(GL_TEXTURE_2D);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, zero);
    glPopMatrix();
}

// 플레이어 원과 단상 아래 사각형(한 변의 절반 kPedHalf)의 충돌: 사각형에서 원 중심에 가장 가까운 점까지가
// 반지름보다 가까우면 그 방향으로 밀어낸다 (벽 충돌과 같은 원-상자 방식)
void Game::PushOutOfPedestals()
{
    if (pedestal.Empty()) return;
    if (puzzle.Ready()) {                    // 그림자 퍼즐의 화로 (반지름 0.22 원)
        const float dx = player.x - puzzle.bx, dz = player.z - puzzle.bz, d = std::hypot(dx, dz), rr = player.radius + 0.22f;
        if (d < rr && d > 1e-4f) player.Move(maze, dx / d * (rr - d + 1e-3f), dz / d * (rr - d + 1e-3f));
    }
    for (int i = 0; i <= 4; ++i) {           // 유물 4개 + 열쇠(퍼즐 단상)
        const Item& it = i < 4 ? items[i] : keyItem;
        if (!it.onMap && !(i == 4 && puzzle.Ready())) continue;
        const float nx = std::clamp(player.x, it.x - kPedHalf, it.x + kPedHalf);
        const float nz = std::clamp(player.z, it.z - kPedHalf, it.z + kPedHalf);
        float dx = player.x - nx, dz = player.z - nz, d = std::sqrt(dx * dx + dz * dz);
        if (d >= player.radius) continue;
        if (d < 1e-4f) { dx = player.x - it.x; dz = player.z - it.z; d = std::max(std::hypot(dx, dz), 1e-4f); }   // 중심이 안에 들어간 경우
        player.Move(maze, dx / d * (player.radius - d + 1e-3f), dz / d * (player.radius - d + 1e-3f));
    }
}

// 자물쇠: 창살 칸 가운데(기둥 줄)에서 플레이어 쪽(미노타우르스 반대쪽)으로 조금 나와, 바깥을 향해 높이 약 1에 걸려 있다.
// lock.item은 앞면이 +z → 창살에서 바깥을 향하는 방향 (dx, dz)으로 돌린다 (yaw = atan2(dx, dz))
void Game::DrawLock() const
{
    if (!hasMinotaur || !lockModel.Loaded() || keyItem.delivered) return;
    float dx = barsX - minoX, dz = barsZ - minoZ;
    const float d = std::max(std::hypot(dx, dz), 1e-4f); dx /= d; dz /= d;
    glPushMatrix();
    glTranslatef(barsX + dx * 0.09f, 0.82f, barsZ + dz * 0.09f);
    glRotatef(std::atan2(dx, dz) * 180.0f / (float)M_PI, 0, 1, 0);
    const Vec3& a = lockModel.boundsMin; const Vec3& b = lockModel.boundsMax;
    const float k = 0.36f / std::max(b.y - a.y, 1e-4f);      // 높이 0.36
    glScalef(k, k, k);
    glTranslatef(-(a.x + b.x) / 2, -a.y, -a.z);              // 뒷면이 창살 기둥에 닿게
    lockModel.DrawOpaque();
    glPopMatrix();
}

// 미노타우르스: 전신 SOR 모델(앞면 +z)을 키 kMinoHeight로 맞춰 칸 가운데 바닥에 세우고 플레이어 쪽으로 돌린다.
// 모델 파일이 없으면 아래 임시 모양(원기둥·구)으로 그린다
static const float kMinoHeight = 2.1f;   // 벽 높이 2.6
void Game::DrawMinotaur() const
{
    if (!hasMinotaur) return;
    glPushMatrix();
    glTranslatef(minoX, 0, minoZ);
    glRotatef(std::atan2(player.x - minoX, player.z - minoZ) * 180.0f / (float)M_PI, 0, 1, 0);   // 플레이어를 바라본다
    if (minoModel.Loaded()) {
        const Vec3& a = minoModel.boundsMin; const Vec3& b = minoModel.boundsMax;
        const float k = kMinoHeight / std::max(b.y - a.y, 1e-4f);
        glScalef(k, k, k);
        glTranslatef(-(a.x + b.x) / 2, -a.y, -(a.z + b.z) / 2);   // 가운데를 칸 중심, 발을 바닥에
        minoModel.DrawOpaque();
        glPopMatrix();
        return;
    }
    GLUquadric* q = gluNewQuadric();
    glColor3f(0.30f, 0.20f, 0.14f);
    glPushMatrix(); glRotatef(-90, 1, 0, 0); gluCylinder(q, 0.45, 0.35, 1.5, 24, 4); glPopMatrix();   // 몸통
    glPushMatrix(); glTranslatef(0, 1.75f, 0.05f); glScalef(1, 0.9f, 1.15f); gluSphere(q, 0.32, 24, 16); glPopMatrix();   // 머리
    glColor3f(0.85f, 0.80f, 0.65f);
    for (int s = -1; s <= 1; s += 2) {   // 뿔
        glPushMatrix(); glTranslatef(0.25f * s, 1.9f, 0); glRotatef(70.0f * s, 0, 0, 1); glRotatef(-90, 1, 0, 0);
        gluCylinder(q, 0.07, 0.0, 0.45, 12, 2); glPopMatrix();
    }
    GLfloat e[] = { 0.9f, 0.3f, 0.1f, 1 }, zero[] = { 0, 0, 0, 1 };
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, e); glColor3f(1, 0.4f, 0.1f);
    for (int s = -1; s <= 1; s += 2) { glPushMatrix(); glTranslatef(0.12f * s, 1.82f, 0.32f); gluSphere(q, 0.04, 8, 6); glPopMatrix(); }   // 눈
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, zero);
    gluDeleteQuadric(q);
    glPopMatrix();
}

// 시네마틱 건너뛰기 원: Space를 누르고 있는 정도를 넘긴다. 짧게 누를 때(kSkipShow 전)는 보이지 않고, 나타날 때 살짝 페이드 인
void Game::UpdateSkipRing()
{
    Cinematic* c = CurrentCinematic();
    if (!c) return;
    const bool show = skipHeld && skipHold >= kSkipShow;
    c->SetSkipRing(skipHold / kSkipHold, show ? std::min(1.0f, (skipHold - kSkipShow) / 0.15f) : 0.0f);
}

void Game::Draw(int w, int h)
{
    if (state == State::Prologue) {
        UpdateSkipRing();
        opening.Draw(w, h);
        return;
    }
    if (state == State::Restore) { UpdateSkipRing(); restore[restoreNow].Draw(w, h); return; }
    if (state == State::Ending)  { UpdateSkipRing(); ending[endingNow].Draw(w, h); return; }
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (state == State::Play) {
        // Projection: 원근 투영
        glMatrixMode(GL_PROJECTION); glLoadIdentity();
        gluPerspective(player.fov, (double)w / std::max(h, 1), 0.05, 80.0);
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();

        // 플레이어가 든 불빛: 카메라를 곱하기 전에 (0,0,0)에 두면 눈 좌표계 원점 = 항상 플레이어 위치
        const float hand = puzzle.Active() ? 0.35f : 1.0f;   // 그림자 퍼즐 화면에서는 손 불빛을 줄여 화로 빛·그림자가 또렷하게
        GLfloat lp[] = { 0, 0, 0, 1 }, ld[] = { 1.0f * hand, 0.86f * hand, 0.66f * hand, 1 }, ls[] = { 0.6f * hand, 0.55f * hand, 0.45f * hand, 1 };
        glLightfv(GL_LIGHT0, GL_POSITION, lp); glLightfv(GL_LIGHT0, GL_DIFFUSE, ld); glLightfv(GL_LIGHT0, GL_SPECULAR, ls);
        glLightf(GL_LIGHT0, GL_CONSTANT_ATTENUATION, 1.0f);
        // 감쇠: 밝기 배율 = 1 / (1 + l·d + q·d²), d = 불빛에서 면까지 거리.
        // 가시거리와 따로 최소 7을 기준으로 둔다 → 등불 전에 안개로 시야를 좁혀도 머리 위 천장·가까운 벽은 어두워지지 않는다
        const float lightRange = std::max(viewDistance, 7.0f);
        glLightf(GL_LIGHT0, GL_LINEAR_ATTENUATION, 0.9f / lightRange);
        glLightf(GL_LIGHT0, GL_QUADRATIC_ATTENUATION, 0.6f / (lightRange * lightRange));

        // 가시거리: 선형 안개. viewDistance 너머는 완전히 어둡다. 안개는 화면 앞쪽 깊이로 계산되므로
        // 머리 위 천장(깊이 ≈ 0)은 거의 받지 않고, 앞으로 뻗은 통로만 어둠에 묻힌다
        GLfloat fog[] = { 0, 0, 0, 1 };
        glEnable(GL_FOG); glFogi(GL_FOG_MODE, GL_LINEAR); glFogfv(GL_FOG_COLOR, fog);
        // 그림자 퍼즐 화면은 벽까지 약 7이라 등불 전이라도 보이게 안개를 9 이상으로
        const float fogEnd = puzzle.Active() ? std::max(viewDistance, 9.0f) : viewDistance;
        glFogf(GL_FOG_START, fogEnd * 0.5f); glFogf(GL_FOG_END, fogEnd);   // 가시거리의 절반까지는 안개 없음

        // View: 카메라 (그림자 퍼즐 화면이면 화로 뒤 고정 시점)
        if (puzzle.Active()) puzzle.ApplyCamera(); else player.ApplyCamera();
        puzzle.SetupLight(time);             // 화로 불빛 (GL_LIGHT2, 월드 좌표)

        // 미노타우르스 방의 횃불: 카메라를 곱한 뒤에 월드 좌표로 두면 방 안에 고정된다
        if (hasMinotaur) {
            const float flicker = 0.9f + 0.1f * std::sin(time * 11.0f) * std::sin(time * 7.3f);
            GLfloat tp[] = { minoX + 0.7f, 2.0f, minoZ + 0.7f, 1 }, td[] = { 1.0f * flicker, 0.6f * flicker, 0.3f * flicker, 1 };
            glEnable(GL_LIGHT1);
            glLightfv(GL_LIGHT1, GL_POSITION, tp); glLightfv(GL_LIGHT1, GL_DIFFUSE, td);
            glLightf(GL_LIGHT1, GL_CONSTANT_ATTENUATION, 0.5f);
            glLightf(GL_LIGHT1, GL_QUADRATIC_ATTENUATION, 0.08f);
        }

        // 1) 불투명한 것 → 2) 반투명한 것 (깊이 버퍼를 먼저 채워야 투명한 것 뒤가 올바르게 가려진다)
        maze.Draw(time);
        props.Draw();                        // 환경 소품 (뼈·두개골·거미줄)
        for (const Item& it : items) if (it.onMap) DrawPedestal(it.x, it.z);   // 아이템을 가져가도 단상은 남는다
        if (keyItem.onMap || puzzle.Ready()) DrawPedestal(keyItem.x, keyItem.z);
        for (const Item& it : items) DrawItem(it, false);
        DrawItem(keyItem, false);
        DrawMinotaur();
        DrawLock();
        puzzle.Draw(time);                   // 화로·조형물·벽의 빛과 그림자 (불투명한 것을 다 그린 뒤: 깊이로 가린 곳을 뺀다)
        World wd = MakeWorld(lastDt);
        for (const Ability& a : RegisteredAbilities()) if (a.drawWorld && IsDelivered(a.item)) a.drawWorld(wd);
        for (const Item& it : items) DrawItem(it, true);
        DrawItem(keyItem, true);
        maze.DrawTransparent(time);
        // 반투명 벽까지 그린 뒤: 능력의 겹쳐 그리기 (아르고스의 눈 음파·실루엣처럼 벽 위에 보여야 하는 것)
        for (const Ability& a : RegisteredAbilities()) if (a.drawOverlay && IsDelivered(a.item)) a.drawOverlay(wd);
        glDisable(GL_FOG);
    }
    DrawHud(w, h);
}

void Game::DrawHud(int w, int h)
{
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); gluOrtho2D(0, w, 0, h);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_LIGHTING); glDisable(GL_DEPTH_TEST);
    Hud::SetScale(Menu::Scale(h));       // HUD 크기: 높이 720 기준 × 창 높이 비례

    if (state == State::Title) {
        // 제목과 소개는 위쪽, 메뉴 패널은 가운데 아래 (DrawMenu). 설정·확인창이 열리면 소개와 조작 안내는 숨긴다
        // 크기는 높이 720 기준 픽셀 × 배율 k (전체 화면에서도 같은 비율)
        const float k = Menu::Scale(h), titleS = 76 * k, ty = h * 0.78f;
        const char* name = "미노타우르스의 미궁";
        // 금빛 글로우: 같은 제목을 주변으로 조금씩 옮겨 아주 옅게(알파 0.07) 여러 번 겹쳐 그림 → 번진 빛
        for (int i = 0; i < 12; ++i) {
            const float a = i * 0.5235988f, r = (i % 2 ? 7.0f : 4.0f) * k;
            TextRender::Draw(name, w / 2.0f + r * std::cos(a), ty + r * std::sin(a), titleS, 1.0f, 0.62f, 0.20f, 0.07f, 1, true);
        }
        TextRender::Draw(name, w / 2.0f + 3 * k, ty - 3 * k, titleS, 0, 0, 0, 0.6f, 1, true);   // 그림자
        TextRender::Draw(name, w / 2.0f, ty, titleS, 0.98f, 0.82f, 0.46f, 1, 1, true);
        if (screen == Screen::Title) {
            const float bodyS = 26 * k;
            TextRender::Draw("미궁에 숨은 유물 네 개를 찾아 미노타우르스에게 가져가세요.", w / 2.0f, h * 0.69f, bodyS, 0.86f, 0.84f, 0.80f, 1, 1);
            TextRender::Draw("아리아드네의 실타래가 출구로 안내합니다.", w / 2.0f, h * 0.69f - bodyS * 1.45f, bodyS, 0.86f, 0.84f, 0.80f, 1, 1);
            const float footS = 18 * k;
            TextRender::Draw("WASD 이동   ·   ↑ ↓ 앞뒤 이동   ·   ← → 회전   ·   마우스 시점 조절", w / 2.0f, 22 * k + footS * 1.5f, footS, 0.72f, 0.72f, 0.72f, 1, 1);
            TextRender::Draw("E 대화 / 유물 줍기 / 건네기   ·   F5 저장   ·   F9 불러오기   ·   Esc 일시정지", w / 2.0f, 22 * k, footS, 0.72f, 0.72f, 0.72f, 1, 1);
        }
    } else if (state == State::Play && puzzle.Active()) {
        // 그림자 퍼즐 화면: 조작 안내만
        const float K = Hud::K();
        TextRender::Draw("벽에 비친 그림자가 무엇을 닮았는지 맞춰 보세요.", w / 2.0f, h - 64 * K, 26 * K, 0.96f, 0.86f, 0.62f, 1, 1);
        TextRender::Draw("A D  좌우로 돌리기    ·    W S  앞뒤로 기울이기    ·    E  돌아가기", w / 2.0f, 40 * K, 20 * K, 0.90f, 0.88f, 0.80f, 1, 1);
    } else if (state == State::Play) {
        // 조준점: 작은 점 (그림자 + 흰 점)
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0, 0, 0, 0.5f); Hud::Disc(w / 2.f, h / 2.f, 4.0f * Hud::K(), 12);
        glColor4f(1, 1, 1, 0.85f); Hud::Disc(w / 2.f, h / 2.f, 2.3f * Hud::K(), 12);
        // 왼쪽 가운데 유물 패널(+ 왼쪽 위 목표 띠), 오른쪽 위 미니맵
        DrawRelicPanel(w, h);
        DrawMinimap(w, h);
        // 상호작용 안내: 키 배지 + 설명 (화면 아래쪽 1/3 지점)
        std::string hint;
        if (NearBars()) {
            const bool hasRelic = CarriesRelic();
            hint = metMinotaur && hasRelic ? "미노타우르스에게 유물 건네기"
                 : metMinotaur && keyItem.carried ? "열쇠로 자물쇠 열기" : "미노타우르스와 대화하기";
        }
        if (keyItem.onMap && !keyItem.carried && !keyItem.delivered && std::hypot(player.x - keyItem.x, player.z - keyItem.z) < kPickRange) hint = "감옥의 열쇠 줍기";
        if (puzzle.Ready() && !puzzle.Solved() && std::hypot(player.x - puzzle.x, player.z - puzzle.z) < kPickRange) hint = "조형물 살펴보기";
        for (const Item& it : items)
            if (it.onMap && !it.carried && !it.delivered && std::hypot(player.x - it.x, player.z - it.z) < kPickRange) hint = std::string(it.name) + " 줍기";
        if (!hint.empty() && screen == Screen::None) Hud::KeyHint(w / 2.f, h * 0.30f, "E", hint);
        // 메시지·대사: 아래 가운데 대화창. 따옴표로 시작하면 미노타우르스의 말
        if (messageTime > 0 && screen == Screen::None) {   // 메뉴가 열려 있으면 숨긴다
            const bool speech = message.rfind("\"", 0) == 0 || message.rfind("“", 0) == 0;
            Hud::Dialog(w, h, speech ? "미노타우르스" : "", message, std::min(1.0f, messageTime / 0.4f));
        }
        World wd = MakeWorld(lastDt);
        for (const Ability& a : RegisteredAbilities()) if (a.drawHud && IsDelivered(a.item)) a.drawHud(wd, w, h);
    }
    DrawMenu(w, h);
    glEnable(GL_DEPTH_TEST); glEnable(GL_LIGHTING);
}

// ───────────── 미니맵 ─────────────
// 오른쪽 위 원 안에 플레이어 주변 반지름 kMapRange만 보여 준다. 바라보는 방향이 항상 위쪽이 되도록 지도를 돌린다.
// 변환 (2D 모델뷰): 원 중심으로 이동 → yaw만큼 회전 → 크기(월드 1 = s 픽셀, z는 화면 아래가 +라서 −s) → 플레이어 위치를 원점으로
// 원 밖으로 나가는 칸은 스텐실 버퍼로 자른다: 먼저 원을 스텐실에 1로 그리고, 지도는 스텐실이 1인 곳에만 그린다.
namespace {
const float kMapRange = 8.0f;      // 보이는 반지름 (월드 단위, 한 칸 = 2) → 주변 약 4칸
const float kMapPixels = 95.0f;    // 화면에서 원의 반지름 (높이 720 기준 픽셀, Hud::K()를 곱해 쓴다)

void Disc(float cx, float cy, float r, int seg = 48)
{
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= seg; ++i) { float a = i * 6.2831853f / seg; glVertex2f(cx + r * std::cos(a), cy + r * std::sin(a)); }
    glEnd();
}
void Ring(float cx, float cy, float r0, float r1, int seg = 48)
{
    glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= seg; ++i) { float a = i * 6.2831853f / seg, c = std::cos(a), s = std::sin(a); glVertex2f(cx + r0 * c, cy + r0 * s); glVertex2f(cx + r1 * c, cy + r1 * s); }
    glEnd();
}
}

void Game::DrawMinimap(int w, int h)
{
    const float k = Hud::K(), R = kMapPixels * k;           // 화면에서 원의 반지름
    const float cx = w - R - 24 * k, cy = h - R - 24 * k;
    const float s = R / kMapRange;                          // 월드 1 → s 픽셀
    GLint stencilBits = 0; glGetIntegerv(GL_STENCIL_BITS, &stencilBits);

    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.20f, 0.16f, 0.11f, 0.94f);                   // 바탕 = 통로 색 (어두운 갈색, 거의 불투명 → 뒤 장면이 어두워도 검은 벽과 구별된다)
    Disc(cx, cy, R);

    if (stencilBits > 0) {                                   // 1) 원 모양을 스텐실에 새긴다 (색은 안 칠함)
        glClear(GL_STENCIL_BUFFER_BIT);
        glEnable(GL_STENCIL_TEST);
        glStencilFunc(GL_ALWAYS, 1, 0xFF); glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        Disc(cx, cy, R - 2 * k);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glStencilFunc(GL_EQUAL, 1, 0xFF); glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);   // 2) 원 안에만 그린다
    }

    glPushMatrix();
    glTranslatef(cx, cy, 0);
    glRotatef(player.yaw, 0, 0, 1);
    glScalef(s, -s, 1);
    glTranslatef(-player.x, -player.z, 0);
    glLineWidth(std::max(1.5f, 2.0f * k));
    int pc, pr; maze.CellOf(player.x, player.z, pc, pr);
    const int reach = (int)std::ceil(kMapRange / maze.cell) + 1;
    // 먼저 벽 안쪽(통로가 아닌 곳, 지도 바깥 포함)을 검게 칠한다 → 통로만 어두운 갈색 바탕으로 남아 길이 또렷하다.
    // 경계선보다 먼저 칠해야 옆 칸의 검은 칸이 선을 덮지 않는다
    glColor4f(0, 0, 0, 1);
    glBegin(GL_QUADS);
    for (int r = pr - reach; r <= pr + reach; ++r)
        for (int c = pc - reach; c <= pc + reach; ++c) {
            const char ch = maze.At(c, r);
            if (ch != '#' && !(ch == '%' && !maze.hiddenOpen)) continue;                        // 눈 전달 전 가짜 벽은 벽처럼 (비밀)
            const float x0 = c * maze.cell, z0 = r * maze.cell, x1 = x0 + maze.cell, z1 = z0 + maze.cell;
            glVertex2f(x0, z0); glVertex2f(x1, z0); glVertex2f(x1, z1); glVertex2f(x0, z1);
        }
    glEnd();
    for (int r = pr - reach; r <= pr + reach; ++r)
        for (int c = pc - reach; c <= pc + reach; ++c) {
            float x, z; maze.CellCenter(c, r, x, z);
            if (std::hypot(x - player.x, z - player.z) > kMapRange + maze.cell) continue;
            // 길을 칸으로 칠하지 않고, 벽과 길이 맞닿은 경계선만 그린다 (외곽선 지도)
            const char ch = maze.At(c, r);
            const float x0 = c * maze.cell, z0 = r * maze.cell, x1 = x0 + maze.cell, z1 = z0 + maze.cell;
            auto wallLike = [&](char k) { return k == '#' || k == 'X' || (k == '%' && !maze.hiddenOpen); };   // 눈 전달 전 가짜 벽은 벽처럼 (비밀)
            if (wallLike(ch)) {
                if (ch == 'X') { if (maze.exitOpen) glColor4f(1.0f, 0.95f, 0.75f, 1); else glColor4f(0.95f, 0.72f, 0.25f, 1); }   // 출구
                else glColor4f(0.92f, 0.82f, 0.60f, 0.95f);                                                                     // 벽 경계
                glBegin(GL_LINES);
                if (!wallLike(maze.At(c, r - 1))) { glVertex2f(x0, z0); glVertex2f(x1, z0); }   // 북쪽 면
                if (!wallLike(maze.At(c, r + 1))) { glVertex2f(x0, z1); glVertex2f(x1, z1); }   // 남쪽 면
                if (!wallLike(maze.At(c - 1, r))) { glVertex2f(x0, z0); glVertex2f(x0, z1); }   // 서쪽 면
                if (!wallLike(maze.At(c + 1, r))) { glVertex2f(x1, z0); glVertex2f(x1, z1); }   // 동쪽 면
                glEnd();
            } else if (ch == '%' && maze.FakeAlpha(c, r) > 0) {                                  // 드러난 가짜 벽: 옅은 파란 칠 + 파란 점선
                const float a = maze.FakeAlpha(c, r), m = 0.15f;
                glColor4f(0.30f, 0.55f, 0.95f, 0.35f * a);
                glBegin(GL_QUADS); glVertex2f(x0 + m, z0 + m); glVertex2f(x1 - m, z0 + m); glVertex2f(x1 - m, z1 - m); glVertex2f(x0 + m, z1 - m); glEnd();
                glColor4f(0.55f, 0.80f, 1.0f, 0.95f * a);
                glBegin(GL_LINES);
                for (int k = 0; k < 4; ++k) {                                                    // 변마다 점선 4토막
                    const float t0 = x0 + m + (x1 - x0 - 2 * m) * (k + 0.2f) / 4, t1 = x0 + m + (x1 - x0 - 2 * m) * (k + 0.8f) / 4;
                    const float u0 = z0 + m + (z1 - z0 - 2 * m) * (k + 0.2f) / 4, u1 = z0 + m + (z1 - z0 - 2 * m) * (k + 0.8f) / 4;
                    glVertex2f(t0, z0 + m); glVertex2f(t1, z0 + m); glVertex2f(t0, z1 - m); glVertex2f(t1, z1 - m);
                    glVertex2f(x0 + m, u0); glVertex2f(x0 + m, u1); glVertex2f(x1 - m, u0); glVertex2f(x1 - m, u1);
                }
                glEnd();
            } else if (ch == '^') {                                                              // 가시 구덩이: 붉은 X
                glColor4f(0.85f, 0.2f, 0.12f, 0.95f);
                const float m = 0.45f;
                glBegin(GL_LINES); glVertex2f(x0 + m, z0 + m); glVertex2f(x1 - m, z1 - m); glVertex2f(x1 - m, z0 + m); glVertex2f(x0 + m, z1 - m); glEnd();
            } else if (ch == 'B') {                                                              // 창살: 통로를 가로지르는 금색 선
                glColor4f(0.95f, 0.72f, 0.25f, 1);
                const bool alongX = !wallLike(maze.At(c, r - 1)) || !wallLike(maze.At(c, r + 1));
                glBegin(GL_LINES);
                if (alongX) { glVertex2f(x0, (z0 + z1) / 2); glVertex2f(x1, (z0 + z1) / 2); } else { glVertex2f((x0 + x1) / 2, z0); glVertex2f((x0 + x1) / 2, z1); }
                glEnd();
            } else if (ch == 'M') {                                                              // 미노타우르스: 붉은 점
                glColor4f(0.95f, 0.25f, 0.1f, 1); glPushMatrix(); glTranslatef((x0 + x1) / 2, (z0 + z1) / 2, 0); Disc(0, 0, 0.35f, 16); glPopMatrix();
            }
        }
    glPopMatrix();
    glLineWidth(1.0f);
    if (stencilBits > 0) glDisable(GL_STENCIL_TEST);

    // 3) 테두리, 북쪽 표시, 가운데 플레이어 화살표 (항상 위쪽)
    glColor4f(0.15f, 0.10f, 0.06f, 0.95f); Ring(cx, cy, R - 2 * k, R + 5 * k);
    glColor4f(0.80f, 0.62f, 0.30f, 1.0f);  Ring(cx, cy, R + 1.5f * k, R + 4 * k);
    {
        // 북쪽(−z)이 화면에서 어디인지: 지도를 yaw만큼 돌렸으므로 북쪽 방향 (0, +1)도 yaw만큼 돈다
        const float a = (90.0f + player.yaw) * 3.14159265f / 180.0f;
        const float nx = cx + (R - 11 * k) * std::cos(a), ny = cy + (R - 11 * k) * std::sin(a);
        glColor4f(0, 0, 0, 0.6f); Disc(nx, ny, 10 * k, 16);
        TextRender::Draw("N", nx, ny - 7 * k, 15 * k, 0.95f, 0.85f, 0.55f, 1.0f, 1, true);
    }
    glColor4f(1.0f, 0.9f, 0.55f, 1);
    glBegin(GL_TRIANGLES); glVertex2f(cx, cy + 9 * k); glVertex2f(cx - 6.5f * k, cy - 6.5f * k); glVertex2f(cx + 6.5f * k, cy - 6.5f * k); glEnd();
    glDisable(GL_BLEND);
}

// ───────────── 저장·불러오기 ─────────────
// 텍스트 파일 한 개. 줄마다 "이름 값". 버전이 다르거나 읽을 수 없는 줄은 무시한다.
//   version 1 / player x z yaw pitch / met 0|1 / item L carried delivered ... (item K = 감옥의 열쇠)
// 위치는 마지막으로 안전했던 곳(safeX, safeZ)을 저장한다 → 대쉬 중 구덩이 위에서 저장해도 안전한 곳에서 시작
std::string Game::DataDir()
{
    const char* base = std::getenv("LOCALAPPDATA");
    std::string dir = base ? std::string(base) + "\\MinotaurLabyrinth" : std::string("Saves");
    CreateDirectoryA(dir.c_str(), nullptr);                  // 이미 있으면 아무 일도 하지 않는다
    return dir;
}

std::string Game::SavePath() { return DataDir() + "\\save.txt"; }

// 설정 파일: 줄마다 "이름 값" (sensitivity 1~10, invertY 0|1, fov 60~90, fullscreen 0|1, headBob 0|1, sfxVolume·musicVolume 0~10). 범위를 벗어나면 잘라 쓴다
void Game::LoadSettings()
{
    FILE* f = std::fopen((DataDir() + "\\settings.txt").c_str(), "r");
    if (!f) return;
    char word[32]; int v = 0;
    while (std::fscanf(f, "%31s %d", word, &v) == 2) {
        const std::string k = word;
        if (k == "sensitivity") settings.sensitivity = std::clamp(v, 1, 10);
        else if (k == "invertY") settings.invertY = v != 0;
        else if (k == "fov") settings.fov = std::clamp(v, 60, 90);
        else if (k == "fullscreen") settings.fullscreen = v != 0;
        else if (k == "headBob") settings.headBob = v != 0;
        else if (k == "sfxVolume") settings.sfxVolume = std::clamp(v, 0, 10);
        else if (k == "musicVolume") settings.musicVolume = std::clamp(v, 0, 10);
    }
    std::fclose(f);
}

void Game::SaveSettings() const
{
    FILE* f = std::fopen((DataDir() + "\\settings.txt").c_str(), "w");
    if (!f) return;
    std::fprintf(f, "sensitivity %d\ninvertY %d\nfov %d\nfullscreen %d\nheadBob %d\nsfxVolume %d\nmusicVolume %d\n",
                 settings.sensitivity, settings.invertY ? 1 : 0, settings.fov, settings.fullscreen ? 1 : 0, settings.headBob ? 1 : 0,
                 settings.sfxVolume, settings.musicVolume);
    std::fclose(f);
}

void Game::ApplySettings()
{
    player.mouseSensitivity = 0.04f + 0.02f * (settings.sensitivity - 1);   // 1 → 0.04, 5 → 0.12(기본), 10 → 0.22 (도/픽셀)
    player.fovBase = player.fov = (float)settings.fov;
    player.bobEnabled = settings.headBob;
    // 설정 10 = 실제 재생 크기 효과음 0.48·배경음 0.36 (처음 들어 본 효과음 8·배경음 6의 60%)
    Sound::SetVolumes(settings.sfxVolume / 10.0f * 0.48f, settings.musicVolume / 10.0f * 0.36f);
    if (settings.fullscreen != fullscreenNow) {              // 바뀌었을 때만 창을 건드린다
        fullscreenNow = settings.fullscreen;
        if (fullscreenNow) glutFullScreen(); else glutLeaveFullScreen();
    }
}

bool Game::HasSave()
{
    FILE* f = std::fopen(SavePath().c_str(), "r");
    if (!f) return false;
    std::fclose(f);
    return true;
}

bool Game::SaveGame()
{
    FILE* f = std::fopen(SavePath().c_str(), "w");
    if (!f) { ShowMessage("저장하지 못했습니다."); return false; }
    std::fprintf(f, "version 1\n");
    std::fprintf(f, "player %.4f %.4f %.3f %.3f\n", safeX, safeZ, player.yaw, player.pitch);
    std::fprintf(f, "met %d\n", metMinotaur ? 1 : 0);
    for (const Item& it : items) std::fprintf(f, "item %c %d %d\n", it.letter, it.carried ? 1 : 0, it.delivered ? 1 : 0);
    std::fprintf(f, "item K %d %d\n", keyItem.carried ? 1 : 0, keyItem.delivered ? 1 : 0);   // 열쇠 (예전 저장 파일에는 없음 → 처음 상태)
    std::fprintf(f, "puzzle %d\n", puzzle.Solved() ? 1 : 0);   // 그림자 퍼즐을 풀었는가
    for (int r = 0; r < maze.Rows(); ++r)                    // 사라지기 시작한 가짜 벽 (불러오면 사라진 상태)
        for (int c = 0; c < maze.Cols(); ++c)
            if (maze.At(c, r) == '%' && maze.FakeAlpha(c, r) < 1.0f) std::fprintf(f, "fakegone %d %d\n", c, r);
    std::fclose(f);
    ShowMessage("저장했습니다.  (F9 불러오기)");
    return true;
}

bool Game::LoadGame()
{
    FILE* f = std::fopen(SavePath().c_str(), "r");
    if (!f) { ShowMessage("저장된 게임이 없습니다."); return false; }
    Reset();                                                 // 처음 상태에서 저장 내용을 덮어쓴다
    char word[32]; int version = 0; bool puzzleSolved = false;
    while (std::fscanf(f, "%31s", word) == 1) {
        const std::string k = word;
        if (k == "version") std::fscanf(f, "%d", &version);
        else if (k == "player") std::fscanf(f, "%f %f %f %f", &player.x, &player.z, &player.yaw, &player.pitch);
        else if (k == "met") { int m = 0; std::fscanf(f, "%d", &m); metMinotaur = m != 0; }
        else if (k == "item") {
            char letter = 0; int carried = 0, delivered = 0;
            std::fscanf(f, " %c %d %d", &letter, &carried, &delivered);
            for (Item& it : items) if (it.letter == letter) { it.carried = carried != 0; it.delivered = delivered != 0; }
            if (letter == 'K') { keyItem.carried = carried != 0; keyItem.delivered = delivered != 0; }
        }
        else if (k == "fakegone") { int c = 0, r = 0; std::fscanf(f, "%d %d", &c, &r); maze.SetFakeAlpha(c, r, 0.0f); }
        else if (k == "puzzle") { int v = 0; std::fscanf(f, "%d", &v); puzzleSolved = v != 0; }
    }
    std::fclose(f);
    if (puzzle.Ready() && (puzzleSolved || keyItem.carried || keyItem.delivered)) { puzzle.SetSolved(); keyItem.onMap = true; }
    if (version != 1 || maze.Collides(player.x, player.z, player.radius)) {   // 지도가 바뀌어 벽 안이면 시작 위치로
        int c, r; if (maze.Find('S', c, r)) maze.CellCenter(c, r, player.x, player.z);
    }
    safeX = player.x; safeZ = player.z;
    // 전달했던 유물의 능력을 다시 적용한다 (등불 시야, 신발 속도 …). 출구는 실타래를 전달했으면 열린다
    maze.exitOpen = IsDelivered('T');
    maze.hiddenOpen = IsDelivered('A');
    World w = MakeWorld(0);
    for (const Item& it : items)
        if (it.delivered)
            for (const Ability& a : RegisteredAbilities()) if (a.item == it.letter && a.onUnlock) a.onUnlock(w);
    state = State::Play;
    screen = Screen::None;
    mouseCentered = false;
    glutSetCursor(GLUT_CURSOR_NONE);
    ShowMessage("저장한 곳에서 이어서 합니다.");
    return true;
}

// ───────────── 유물 패널 (왼쪽 가운데, 세로) ─────────────
// 머리 줄 "유물 n / 4", 원형 슬롯 4개, 아래 띠에 다음 목표.
// 슬롯에는 실제 SOR 조립 모델을 작은 3D 뷰포트로 천천히 돌려 그린다.
//   못 찾은 유물: 안개를 "완전히 짙게" 켜서 모든 픽셀을 안개색으로 → 검은 실루엣 (모델 모양 그대로)
//   찾은 유물(들고 있음): 원래 색 / 전달한 유물: 원래 색 + 금색 고리
std::string Game::Objective() const
{
    if (metMinotaur && keyItem.carried && !CarriesRelic())
        return AllDelivered() ? "열쇠로 창살의 자물쇠를 열어라" : "남은 유물을 찾아 미노타우르스에게 가져가라";
    if (maze.exitOpen) return "빛나는 실을 따라 출구로 가라";
    if (!metMinotaur) return "창살 너머의 존재를 찾아 말을 걸어라";
    for (const Item& it : items) if (it.carried) return "유물을 미노타우르스에게 가져가라";
    for (const Item& it : items) if (!it.delivered) return std::string(it.name) + "을(를) 찾아라";
    return "출구로 가라";
}

void Game::DrawRelicPanel(int w, int h)
{
    // 다음 목표: 왼쪽 위 작은 띠 (세로 패널은 폭이 좁아 문장이 들어가지 않으므로 따로)
    {
        const float K = Hud::K(), ts = 18 * K, tw = TextRender::Width(Objective(), ts);
        const float bx = 22 * K, bh = ts + 18 * K, by = h - 22 * K - bh;
        Hud::Panel(bx, by, tw + 32 * K, bh, 0.6f);
        TextRender::Draw(Objective(), bx + 16 * K, by + 10 * K, ts, 0.95f, 0.90f, 0.78f, 1.0f, 0);
    }
    // 유물 패널: 화면 왼쪽 가운데(9시 방향)에 세로로. 크기는 높이 720 기준 픽셀 × 배율 k (0.72배로 화면을 덜 가리게)
    const float k = Hud::K() * 0.72f;
    const float slotR = 42 * k, gap = 104 * k, pad = 22 * k, headerH = 70 * k;
    const float pw = slotR * 2 + pad * 2, ph = pad + headerH + gap * 3 + slotR * 2 + pad;
    const float px = 22 * Hud::K(), py = (h - ph) / 2;
    Hud::Panel(px, py, pw, ph);
    int found = 0; for (const Item& it : items) if (it.carried || it.delivered) ++found;
    TextRender::Draw("유물", px + pw / 2, py + ph - pad - 22 * k, 22 * k, 0.92f, 0.80f, 0.55f, 1.0f, 1, true);
    TextRender::Draw(std::to_string(found) + " / 4", px + pw / 2, py + ph - pad - 58 * k, 30 * k, 1.0f, 0.95f, 0.85f, 1.0f, 1, true);
    glColor4f(0.80f, 0.62f, 0.32f, 0.5f);                                // 머리 아래 구분선
    const float lineY = py + ph - pad - headerH + 2 * k;
    glBegin(GL_LINES); glVertex2f(px + 12 * k, lineY); glVertex2f(px + pw - 12 * k, lineY); glEnd();

    const float cx = px + pw / 2, topCy = py + ph - pad - headerH - 8 * k - slotR;
    for (int i = 0; i < 4; ++i) {
        const Item& it = items[i];
        const float cy = topCy - gap * i;                                // 위에서 아래로 등불 → 신발 → 눈 → 실타래
        const bool have = it.carried || it.delivered;
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(have ? 0.16f : 0.035f, have ? 0.12f : 0.03f, have ? 0.08f : 0.025f, 0.92f); Hud::Disc(cx, cy, slotR);
        if (it.delivered) {                                               // 전달: 금색 고리가 은은히 빛남
            const float p = 0.75f + 0.25f * std::sin(time * 2.5f + i);
            glColor4f(1.0f * p, 0.78f * p, 0.30f * p, 1.0f); Hud::Ring(cx, cy, slotR - k, slotR + 4 * k);
        } else if (it.carried) {
            glColor4f(0.95f, 0.92f, 0.85f, 0.9f); Hud::Ring(cx, cy, slotR - k, slotR + 2.5f * k);
        } else {
            glColor4f(0.45f, 0.36f, 0.22f, 0.9f); Hud::Ring(cx, cy, slotR - k, slotR + 1.5f * k);
        }

        // 슬롯 안 3D: 뷰포트를 슬롯 크기로, 깊이는 그 사각형만 지운다
        GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
        const int sx = (int)(cx - slotR + 4 * k), sy = (int)(cy - slotR + 4 * k), ss = (int)(slotR * 2 - 8 * k);
        glViewport(sx, sy, ss, ss);
        glEnable(GL_SCISSOR_TEST); glScissor(sx, sy, ss, ss);
        glClear(GL_DEPTH_BUFFER_BIT);
        glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); gluPerspective(30, 1, 0.1, 20);
        glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
        GLfloat lp[] = { 0.4f, 0.6f, 1.0f, 0 }, ld[] = { 1, 0.95f, 0.85f, 1 };   // 슬롯 전용 방향광 (카메라 기준)
        glLightfv(GL_LIGHT0, GL_POSITION, lp); glLightfv(GL_LIGHT0, GL_DIFFUSE, ld);
        glLightf(GL_LIGHT0, GL_CONSTANT_ATTENUATION, 1); glLightf(GL_LIGHT0, GL_LINEAR_ATTENUATION, 0); glLightf(GL_LIGHT0, GL_QUADRATIC_ATTENUATION, 0);
        glDisable(GL_LIGHT1);
        gluLookAt(0, 0.35, 2.6, 0, 0, 0, 0, 1, 0);
        glEnable(GL_DEPTH_TEST); glEnable(GL_LIGHTING);
        if (!have) {                                                      // 실루엣: 완전히 짙은 안개 → 모든 픽셀이 안개색
            GLfloat fc[] = { 0.20f, 0.16f, 0.12f, 1 };                  // 어두운 슬롯 위에서 모양이 보이는 흑갈색
            glEnable(GL_FOG); glFogi(GL_FOG_MODE, GL_LINEAR); glFogfv(GL_FOG_COLOR, fc); glFogf(GL_FOG_START, -2); glFogf(GL_FOG_END, -1);
        }
        glRotatef(have ? time * 35.0f : 25.0f, 0, 1, 0);                  // 찾은 유물만 천천히 돈다
        if (it.model.Loaded()) {
            const Vec3& a = it.model.boundsMin; const Vec3& b = it.model.boundsMax;
            const float size = std::max(std::max(b.x - a.x, b.y - a.y), b.z - a.z);
            const float fit = 1.05f / std::max(size, 1e-4f);
            glScalef(fit, fit, fit);
            glTranslatef(-(a.x + b.x) / 2, -(a.y + b.y) / 2, -(a.z + b.z) / 2);
            it.model.DrawOpaque();
            if (have) it.model.DrawTransparent();
        } else {
            glColor3fv(it.color); glutSolidSphere(0.35, 20, 14);
        }
        glDisable(GL_FOG); glDisable(GL_LIGHTING); glDisable(GL_DEPTH_TEST);
        glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
        glDisable(GL_SCISSOR_TEST);
        glViewport(vp[0], vp[1], vp[2], vp[3]);
        glFrontFace(GL_CCW);
        // 획득 연출: 주운 뒤 1초 동안 금빛 고리가 슬롯 밖으로 퍼지며 사라진다
        const float since = time - it.foundAt;
        if (since >= 0 && since < 1.0f) {
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            const float r = slotR + since * 30 * k;
            glColor4f(1.0f, 0.82f, 0.4f, 1.0f - since); Hud::Ring(cx, cy, r, r + 5 * k);
            glColor4f(1.0f, 0.9f, 0.6f, 0.5f * (1.0f - since)); Hud::Disc(cx, cy, slotR);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
    }
}
