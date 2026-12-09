# 팀 작업 규칙 (CONTRIBUTING)

> **AI(Claude, ChatGPT, Copilot 등)로 작업할 때는 이 파일을 먼저 읽히고 시작한다.**
> 사람과 AI 모두 아래 규칙을 따른다. 규칙을 바꾸고 싶으면 PR로 제안한다.

프로젝트: **OpenGL 기반 SOR 모델러 + 3D 미로 게임** (컴퓨터그래픽스 기말 프로젝트)
주제: 미노타우르스와 미궁 — 아이템(SOR 모델)을 미노타우르스에게 가져가면 능력을 얻는다.

---

## 0. 처음 시작하기 — "맡은 SOR 시작" (사람·AI 공통)

> AI에게: 아래 순서대로 진행하고, **자기 담당 파일만** 만들고 고친다. main에 직접 push하지 않는다. 막히면 사용자에게 묻는다.

1. **저장소 받기**
   ```
   git clone https://github.com/dkdus5566-dev/Computer-Graphics   # 처음일 때
   git switch main && git pull                                    # 이미 있을 때
   ```
2. **빌드 확인:** `CG_Final.slnx` 열기 → **Debug | x86** → 빌드. 실패하면 단톡에 알리기 (혼자 설정 고치지 않기).
3. **내 브랜치 만들기:** `git switch -c feature/<아이템>` — 예: `feature/lamp`, `feature/argos-eye`, `feature/ariadne-thread`, `feature/hermes-shoes`
4. **아이템 설계서와 프로파일 작성 (지금 단계의 "SOR 시작"):**
   `docs/items/_TEMPLATE.md`를 복사해 `docs/items/<아이템>.md`로 만들고 채운다.
   - 부품 나누기, 부품별 **2D 프로파일 점 좌표**(x=반지름 ≥ 0, y=높이, 전체 높이 ≈ 1), 분할 수
   - 재질·색, 부품 조립(위치·회전·크기)
   - 게임 능력 사양(키, 지속 시간, 쿨타임, 다른 기능과의 연동)
   - AI는 레퍼런스를 보고 부품 안을 먼저 제안하고, 사용자가 고른 뒤 `Models/<아이템>_*.prof`까지 만든다.
   - 저장소 밖 임시 프로그램으로 조립해 네 방향에서 확인한다 (뚫고 나오거나 겹치거나 떠 있는 곳).
5. **사람이 모델러에서** `.prof`를 열어 고치고 `.dat`으로 저장한다 (2-1). AI는 저장된 파일을 검사한다.
6. **커밋 → push → PR:** 설계서, `.prof`, `.dat`, `docs/ai-log/<담당>.md`를 함께 올린다. **AI 기록이 없으면 자동 검사가 실패한다.**
   게임 능력 코드는 미로 기반(이동·충돌)이 main에 들어온 뒤 `MazeGame/<Item>.cpp`에 작성.

> **이미 시작한 사람:** 프롬프트를 다시 줄 필요 없다. `AGENTS.md`의 "작업을 시작할 때마다"를 따르면 된다. 설계서만 먼저 올렸다면 5번부터 이어서 한다.

### 현재 진행 상황
| 작업 | 상태 | 브랜치 |
|---|---|---|
| 기본 구조·빌드 설정 | ✅ main | — |
| SOR 모델러 (`Common/` Mesh·파일 입출력·SOR 생성 + `SORModeler/`) | ✅ 1차 완성 (헤르메스의 신발 담당) — 사용법은 아래 2-1 | `feature/sor-modeler` |
| 미로·플레이어 이동·충돌·카메라 기반 (`MazeGame/`, `Maps/`) | ✅ 1차 완성 (헤르메스의 신발 담당) — 능력 붙이는 법은 아래 2-2 | `feature/maze-base` |
| 아이템 설계서 4종 | ⏳ 각자 | `feature/<아이템>` |

> 진행 상황이 바뀌면 이 표를 PR로 갱신한다.

---

## 1. 빌드 환경

| 항목 | 값 |
|---|---|
| IDE | Visual Studio 2026 (툴셋 **v145**), "C++를 사용한 데스크톱 개발" + Windows SDK |
| 플랫폼 | **Debug \| x86 (Win32) 전용** — freeglut.dll이 x86용뿐 |
| 그래픽스 | OpenGL (고정 파이프라인) + freeglut 3.2.1 (`freeglut/`, 저장소에 포함) |
| 언어 | C++17 |
| 솔루션 | `CG_Final.slnx` |

- 빌드하면 exe가 `Bin/Debug/`에 생기고 `freeglut.dll`이 자동 복사된다. exe는 git에 없으므로 **각자 PC에서 빌드**한다.
- 게임 실행: VS에서 MazeGame을 시작 프로젝트로 → F5. 또는 저장소 폴더에서 `.\Bin\Debug\MazeGame.exe` (`Maps/`, `Models/`를 상대경로로 읽는다).
- **글꼴:** 게임 글자는 Noto Serif KR(`Fonts/`, SIL OFL 1.1)을 쓴다. OFL이라 `Fonts/OFL.txt`와 함께 저장소·제출 파일에 넣어 배포할 수 있다 (글꼴만 따로 판매 금지). 제출할 때 `Bin/` 옆에 `Fonts/` 폴더도 넣는다.
- 디버그 실행 시 작업 폴더 = **저장소 루트**. 파일 경로는 항상 상대경로 (`"Models/xxx.dat"`). 절대경로(`C:\...`) 금지.

---

## 2-1. SOR 모델러 사용법

**실행:** VS에서 SORModeler를 시작 프로젝트로 → F5. 또는 PowerShell에서
```
cd <저장소 폴더>
.\Bin\Debug\SORModeler.exe
```
> exe를 더블클릭해도 저장소의 `Models/`를 찾아 쓴다. 시작할 때 콘솔에 나오는 **"모델 폴더"**가 저장소의 `Models`인지 확인한다. 열지 않은 파일에 저장하면 덮어쓸지 물어본다.

| 조작 | 기능 |
|---|---|
| 왼쪽 화면 클릭 / 드래그 / 오른쪽 클릭 | 프로파일 점 추가 / 이동 / 삭제 (x = 반지름, y = 높이, **위에서 아래로** 찍기) |
| U / X | 마지막 점 취소 / 전부 지우기 |
| C | 곡선(Catmull-Rom) 켜기/끄기 |
| + / − , A | 분할 수 변경 / 회전 각도 직접 입력(콘솔) |
| G | 회전 범위 입력(콘솔): 360 = 한 바퀴, 180 = 반 바퀴 (반원 띠처럼 일부만 도는 모양) |
| 오른쪽 화면 드래그 / 휠 / R | 시점 회전 / 확대 / 초기화 |
| F / W / N | 면 / 와이어프레임 / 법선 표시 |
| **S** | 저장 → `Models/<이름>.dat`(Mesh) + `Models/<이름>.prof`(프로파일). **콘솔 창에 이름 입력** |
| O | `Models/<이름>.prof` 열어서 다시 편집 |

- 빨간 선 = 회전축(Y축), 점선 = 높이 1 기준, 바닥 = y 0 → 팀 좌표 규칙에 맞게 그리면 된다.
- 게임에서 불러오기: `#include "Mesh.h"` → `Mesh m; LoadMesh("Models/lamp_body.dat", m);` → 변환(glTranslate/glRotate/glScale) 후 `DrawMesh(m);`
- 콘솔에 한글을 출력하는 프로그램은 `main()` 첫 줄에서 `InitConsoleUtf8();` 호출 (`#include "ConsoleUtf8.h"`). 소스는 `/utf-8`로 컴파일된다 (`Shared.props`).
- 모델을 다 만들면 `.dat`과 `.prof`를 **둘 다** 커밋한다 (`.prof`가 있어야 나중에 수정 가능).

## 2-2. 미로 게임 구조와 능력 붙이기

| 파일 | 하는 일 |
|---|---|
| `MazeGame/main.cpp` | 창, OpenGL 기본 상태, GLUT 콜백 |
| `MazeGame/Game.*` | 시작 화면 → 탐색(E로 줍기, 미노타우르스에게 전달 → 능력 해금) → 출구 탈출 |
| `MazeGame/Maze.*` | `Maps/maze.txt` 읽기, 벽·바닥 그리기, 원-상자 벽 충돌 |
| `MazeGame/Player.*` | 1인칭 카메라, 이동(작은 단계로 나눠 축별 충돌 → 벽을 따라 미끄러짐), 헤드 밥(실제로 움직인 거리만큼 걸음 위상이 나아가 눈 위치·고개 기울기를 흔듦) |
| `MazeGame/ItemModel.*` | 아이템 조립 파일 `Models/<아이템>.item` 읽기·그리기 |
| `MazeGame/Ability.h` | 아이템 능력 연결 지점 |
| `MazeGame/Cinematic.*` | 벽화 컨셉 시네마틱: 그림 + 한글 자막, 페이드 인·아웃, 장면은 검은 화면을 거쳐 전환. 자막 없는 장면은 그림만 보여 주고 넘어가며, `Load`에 재생 빠르기 배율(`pace`)과 글자·회반죽 효과를 빼는 `plain`을 줄 수 있다 |
| `MazeGame/Hud.*` | HUD 공용 그리기: 청동 테두리 패널, 키 배지, 원형 능력 게이지(`Hud::RadialGauge`), 대화창. 크기는 높이 720 기준 픽셀 × `Hud::K()`(창 높이 비례) |
| `MazeGame/Menu.*` | 메뉴 패널 그리기(시작 화면·일시정지·설정·확인창·탈출 화면 공용). 무엇을 할지는 `Game.cpp`의 `MenuItems`/`Activate` |
| `MazeGame/Sound.*` | 소리: Windows MCI(`mciSendString`, winmm)로 `Sounds/<이름>.mp3` 재생. `Sound::Play("이름")` 한 번, `Sound::Loop("이름", 음량)` 반복(매 프레임 불러도 됨)·`StopLoop`. 효과음·배경음 크기는 설정 메뉴 |
| `MazeGame/ShadowPuzzle.*` | 그림자 퍼즐(K 칸): 화로 점광원과 벽 평면으로 만든 평면 투영 행렬 `M = (P·L)I − L·Pᵀ`로 조형물 그림자를 벽에 그린다 (스텐실로 벽 면 안에 한 번만). 조형물은 열쇠 부품마다 광원 중심 t배 닮음 변환이라 정답 각도에서만 그림자가 열쇠 모양. `ItemModel::DrawSinglePart`로 부품을 하나씩 그린다 |
| `MazeGame/TextRender.*` | 게임 전체 글자: Noto Serif KR(`Fonts/`)을 GDI+로 텍스처에 그려 붙인다. `TextRender::Draw("글자", x, y, 크기, r, g, b)` |
| `MazeGame/HermesShoes.cpp` | 헤르메스의 신발 능력: 이동속도 ×1.25, Shift 대쉬 |
| `MazeGame/Lamp.cpp` | 등불 능력 **기본 버전**: 가시거리 4.5 → 14 |
| `MazeGame/ArgosEye.cpp` | 아르고스의 눈 능력 **기본 버전**: Q → 쓴 자리에서 음파가 퍼져 닿은 유물·미노타우르스를 실루엣으로 표시, 쿨타임 8초 |
| `MazeGame/AriadneThread.cpp` | 실타래 능력 **기본 버전**: 출구까지 빛나는 실 — BFS 경로를 Catmull-Rom 곡선으로, 보라·금 두 가닥이 꼬인 발광 띠, 흐르는 빛·반짝이, 켤 때 풀려 나감 (T로 켜고 끄는 토글, 오른쪽 아래 게이지) |

- **게임 흐름 (메트로베니아식, 고정 지도):** 가운데 방에 갇힌 미노타우르스(아군)에게 창살 앞에서 말을 건다 → 미로에서 유물을 주워 전달하면 고쳐 주고 능력이 생긴다 → 능력으로 전에 못 가던 곳을 지난다.
  지도는 31×25칸: 아래 절반이 남쪽 구역, 위 절반은 가운데 미노타우르스 방을 사이에 두고 동쪽·북쪽(서쪽 위) 구역으로 나뉜다.
  남쪽에서 등불·아르고스의 눈 → **가짜 벽**(눈 전달 전에는 진짜 벽, 전달 후 미니맵에 드러나고 지나갈 수 있으며 닿으면 서서히 사라짐) 너머 동쪽에서 신발 → **가시 구덩이**(대쉬로만 넘음) 너머 북쪽에서 실타래 → 출구.
- **그림자 퍼즐:** 북쪽 구역 서쪽 끝 회랑의 `K` 칸 단상 위에 열쇠 부품이 흩어진 조형물이 떠 있고, 화로 불빛이 그 그림자를 서쪽 벽에 비춘다. E → 퍼즐 화면(시점 고정): A D 좌우로 돌리기, W S 앞뒤로 기울이기, E·Esc 돌아가기. 좌우·앞뒤 모두 6° 안이면 풀리고(수리 소리) 1.5초 동안 조각이 모여 진짜 열쇠가 단상 위에 나타난다. `K` 칸은 한쪽 1~2칸 안에 벽, 반대쪽으로 2칸 이상 길이 있어야 한다 (`ShadowPuzzle::Setup`). 풀었는지는 저장된다.
- **열쇠와 엔딩:** 그림자 퍼즐로 얻는 감옥의 열쇠(`Models/key.item`)는 유물 4칸과 따로 관리한다 (`Game::keyItem`). 유물 4개를 모두 전달한 뒤 열쇠를 들고 창살 앞에서 E → 창살의 자물쇠(`Models/lock.item`)를 열고 **엔딩 2**(`Story/ending2.txt`, 함께 찾은 자유). 그 전에 내밀면 미노타우르스가 유물부터 가져오라고 한다. 열쇠를 쓰지 않고 출구로 나가면 **엔딩 1**(`Story/ending1.txt`, 홀로 찾은 자유). 엔딩은 오프닝과 같은 조작으로 재생(`State::Ending`)하고 끝나면 탈출 화면.
- **오프닝:** 시작 화면에서 Enter → `Story/opening.txt` 대본대로 시네마틱 (Space/Enter 다음 자막, Space를 1초 길게 누르면 건너뛰기 — 누르는 동안 오른쪽 아래 안내 글자 바로 옆 원이 차오름) → 미로. 자막은 대본 파일만 고치면 된다 (형식은 파일 맨 위). 그림은 `Images/story/`.
- **유물 복원 장면:** 창살 앞에서 유물을 건네면 `Story/fix_<유물>.txt`(lamp·hermes·argos·ariadne)를 2.2배 빠르게, 장면 제목과 회반죽(금·얼룩) 효과 없이 그림만 재생한다 (`State::Restore`). 여러 개를 한꺼번에 건네면 하나씩 이어서 재생하고, 짧게 눌러 넘기기는 막혀 있고 Space를 1초 길게 누르면 그 유물 장면을 건너뛴다 (오른쪽 아래 안내 "Space 길게 눌러 건너뛰기", 오프닝과 같은 자리). 끝나면 게임으로 돌아와 하단 대화창에 유물마다 "○○이 복원되었습니다. (키)를 눌러 사용할 수 있습니다."가 4초씩 차례로 나온다 (`messageQueue`, 등불은 키가 없어 복원 문구만). 능력 코드(`onUnlock`)가 띄운 메시지는 전달할 때 쓰이지 않는다.
- **메뉴:** 시작 화면은 새로 시작 / 이어하기(저장이 있을 때) / 설정 / 게임 종료. 플레이 중 **Esc는 일시정지 메뉴**(시간·능력이 멈춤): 계속하기 / 저장하기 / 불러오기 / 설정 / 시작 화면으로 / 게임 종료. 진행을 잃는 선택(불러오기·시작 화면으로·종료, F9)은 확인창을 거치고 기본 선택은 "아니오". W S·↑ ↓ 고르기, Enter 선택, Esc 뒤로, 마우스로도 고를 수 있다.
- **개발자 모드 (이스터에그):** 시작 화면에서 숫자 `0` `9` `2` `6`을 차례로 누르면 오프닝 없이 처음 위치에서 유물 4개를 든 채로 시작한다 (`Game::DevStart`). 창살 앞에서 E로 전달하면 모든 능력이 생긴다. 열쇠는 주지 않으므로 그림자 퍼즐(K)을 직접 풀어 얻고, 창살 앞에서 E를 누르면 자물쇠를 열어 엔딩 2. 능력·연출·퍼즐을 빨리 시험할 때 쓴다.
- **소리 (`Sounds/`):** 미로 안에서는 바람 소리를 작게 반복하고, 20~40초마다 미로 소리(돌·먼지·물방울·음산한 소리·배경음악) 하나를 무작위로 낸다. 걸은 거리 1.1마다 발자국(세 가지 중 직전과 다른 것), 창살에 가까울수록 미노타우르스 숨소리가 커진다. 첫 대화·유물 줍기·전달(수리, 등불은 따로 하나 더)·탈출에 소리, 능력 소리는 각 능력 파일에서 `Sound::Play`(Q 눈, Shift 돌진, T 실 켜기 + 켜져 있는 동안 실 소리 반복). 소리 파일 이름은 영문, 긴 파일은 필요한 부분만 잘라 넣었다.
- **설정:** 마우스 감도(1~10), 마우스 상하 반전, 시야각(60~90°), 전체 화면, 화면 흔들림(헤드 밥), 효과음 크기·배경음 크기(0~10, 기본 10). ← →로 바꾸면 바로 적용되고 `%LOCALAPPDATA%\MinotaurLabyrinth\settings.txt`에 저장돼 다음 실행에도 유지된다. 능력이 시야각을 잠깐 바꿀 때는 `player.fovBase`(설정값)로 되돌린다.
- **저장·불러오기:** F5 저장, F9 불러오기(확인 후), 시작 화면의 이어하기(오프닝 없이). 파일은 `%LOCALAPPDATA%\MinotaurLabyrinth\save.txt` (저장소 밖). 위치·방향, 주운·전달한 유물과 열쇠, 그림자 퍼즐을 풀었는지, 미노타우르스 대화 여부를 저장하고, 불러오면 전달한 유물의 능력(`onUnlock`)을 다시 적용한다.
- **HUD (Dark Deception식 구성 참고):** 왼쪽 가운데 세로 유물 패널("유물 n / 4", 슬롯 4개에 실제 SOR 모델 — 못 찾으면 실루엣, 찾으면 원래 색, 전달하면 금색 고리), 왼쪽 위 다음 목표 띠, 오른쪽 위 미니맵, 오른쪽 아래 원형 능력 게이지, 아래 가운데 대화창(따옴표로 시작하는 메시지는 미노타우르스 이름표), 상호작용은 키 배지. 능력 게이지는 각 능력 파일의 `drawHud`에서 `Hud::RadialGauge`를 부른다. 마지막 인자에 남은 쿨타임(초)을 넘기면 LoL 스킬 아이콘처럼 회색 부채꼴이 걷히고 가운데에 남은 초가 나온다. 그다음 인자 `active`를 켜면(토글 능력이 켜져 있을 때, 예: 실타래) 테두리를 따라 빛이 시계 방향으로 돈다.
- **미니맵:** 화면 오른쪽 위 원 안에 주변 약 4칸만 보인다 (`Game.cpp`의 `DrawMinimap`, 범위 `kMapRange`). 벽 안쪽은 검게 칠하고 벽과 길의 경계선을 그린다(가시 구덩이는 붉은 X, 창살은 금색 선), 바라보는 방향이 위쪽, 가짜 벽은 눈 전달 전에는 벽처럼·전달 후에는 파란 점선 칸, 아이템은 표시하지 않는다.
- **지도:** `Maps/maze.txt` 글자로 고친다 (`#` 벽, `S` 시작, `M` 미노타우르스, `B` 창살, `%` 가짜 벽, `^` 가시 구덩이, `X` 출구, `L H A T` 아이템, `K` 그림자 퍼즐 → 감옥의 열쇠). 파일 맨 위 설명 참고.
- **단상:** 아이템은 단상 위에 떠 있다. 단상은 분할 4인 SOR(`Models/pedestal.prof`/`.dat`, 옆면 4개가 위로 좁아지는 사다리꼴, 윗면은 낮은 피라미드)이고, 게임에서 면 법선과 돌 텍스처로 그린다. 플레이어는 단상을 통과하지 못한다.
- **아이템 모델:** `Models/<아이템>.item`에 부품 `.dat`과 변환·색을 적는다. 형식은 `MazeGame/ItemModel.h` 맨 위 설명, 예시는 `Models/hermes.item`, `Models/lamp.item`. 파일이 없으면 게임에서 임시 구로 보인다. 아르고스는 `Models/argos.item`, 실타래는 `Models/ariadne.item`. 미노타우르스는 `Models/study_minotaur_cloaked.item`(전신, 앞면 +z)을 키 2.1로 맞춰 칸 가운데 바닥에 세우고 플레이어 쪽으로 돌려 그린다 (`Game::DrawMinotaur`, 파일이 없으면 임시 모양).
- **기본 버전:** `Lamp.cpp`, `ArgosEye.cpp`, `AriadneThread.cpp`는 게임 전체를 끝까지 해 볼 수 있도록 미로 기반 담당이 최소 기능만 넣어 둔 것이다. **각 담당이 자기 파일을 자유롭게 고치고 늘린다** (수치, 효과, 키 등).
- **능력:** 미로 기반 파일은 고치지 않는다. 자기 파일(`MazeGame/<Item>.cpp`)에서 `RegisterAbility`를 한 번 호출한다. 예시와 쓸 수 있는 정보(`World`)는 `MazeGame/Ability.h`, 실제 예는 `MazeGame/HermesShoes.cpp`.
  - 등불: `w.viewDistance`(가시거리 = 안개가 완전히 짙어지는 거리, 기본 4.5)를 늘린다. 손에 든 불빛의 감쇠는 최소 7 기준이라 가시거리가 짧아도 머리 위 천장·가까운 벽은 어두워지지 않는다.
  - 아르고스의 눈: 쓴 자리에서 옅은 파란 음파 고리가 퍼지고, 고리가 닿은 유물·미노타우르스가 벽 너머로 실루엣(`Game::DrawSilhouette`)으로 잠시 보인다. 그리기는 능력의 `drawOverlay`(3D 장면 맨 위)에서 한다. 가짜 벽은 눈을 전달하면 `Game.cpp`가 `maze.hiddenOpen`을 켜 Q 없이 지나갈 수 있고(`UpdateFakeWalls`: 닿으면 1.2초 동안 투명해지며 사라짐), 미니맵에 표시된다. 쿨타임·키(Q)·음파 수치는 담당이 정한다. **눈 능력이 없으면 신발 구역에 갈 수 없다.**
  - 실타래: 전달하면 출구가 열리는 것은 미로 기반에 들어 있다. 길 안내 같은 효과를 붙인다.
  ```cpp
  #include "Ability.h"
  static void OnUnlock(World& w) { w.viewDistance = 14.0f; }   // 전달한 순간 한 번
  static bool registered = RegisterAbility({ 'L', OnUnlock });
  ```
- 미로 기반에 필요한 기능이 있으면 미로 기반 담당에게 먼저 말한다.

---

## 2. 폴더 구조와 담당

```
CG_Final.slnx
Shared.props          ← 공통 빌드 설정 (수정은 팀 합의 후 PR로)
freeglut/             ← 수정 금지
Common/               ← 모델러·게임 공용 코드 (Mesh, 파일 입출력, SOR 생성)
SORModeler/           ← SOR 모델러 (프로파일 → 3D Mesh → .dat 저장)
MazeGame/             ← 미로 게임
Maps/                 ← 미로 지도 (maze.txt)
Story/                ← 시네마틱 대본 (opening.txt)
Images/story/         ← 시네마틱 그림 (1280×720 JPG)
Sounds/               ← 게임 소리 (mp3)
Fonts/                ← 게임 글꼴 (Noto Serif KR Regular·Bold + OFL.txt 라이선스)
Models/               ← SOR 모델 데이터 (.dat 등)
docs/items/           ← 아이템 설계서 (_TEMPLATE.md 복사해서 작성)
docs/ai-log/          ← 담당별 발표용 AI 활용 기록 (_TEMPLATE.md 복사해서 작성)
.github/              ← PR 템플릿, 자동 빌드 검사(workflows/build.yml), Copilot 안내
AGENTS.md, CLAUDE.md  ← AI 도구가 자동으로 읽는 팀 규칙 안내 (본문은 이 파일)
```

| 아이템 (SOR) | 능력 | 브랜치 | 설계서 | 게임 코드 | 모델 파일 |
|---|---|---|---|---|---|
| 등불 | 가시거리 확보 | `feature/lamp` | `docs/items/lamp.md` | `MazeGame/Lamp.cpp` | `Models/lamp_*.dat` |
| 헤르메스의 신발 | 대쉬 | `feature/hermes-shoes` | `docs/items/hermes-shoes.md` | `MazeGame/HermesShoes.cpp` | `Models/hermes_*.dat` |
| 아르고스의 눈 | 텔레파시 (실타래 발광) | `feature/argos-eye` | `docs/items/argos-eye.md` | `MazeGame/ArgosEye.cpp` | `Models/argos_*.dat` |
| 아리아드네의 실타래 | 탈출 | `feature/ariadne-thread` | `docs/items/ariadne-thread.md` | `MazeGame/AriadneThread.cpp` | `Models/ariadne_*.dat` |

> 파일 이름이 담당별로 나뉘어 있으므로 **서로 같은 파일을 고칠 일이 없다.** 공용 파일(`Common/`, `MazeGame/main.cpp` 등)을 고쳐야 하면 먼저 알린다.

### 게임 입력 키 배정 (제안 — 겹치지 않게)
| 키 | 기능 | 담당 |
|---|---|---|
| W A S D / 방향키 | 이동·회전 | 미로 기반 |
| 마우스 | 시점 (선택) | 미로 기반 |
| E | 상호작용 (아이템 줍기, 미노타우르스에게 전달) | 미로 기반 |
| Shift | 대쉬 | 헤르메스의 신발 |
| F | 등불 켜기/끄기 (필요 시) | 등불 |
| Q | 텔레파시 사용 (필요 시) | 아르고스의 눈 |
| T | 실타래 사용 (필요 시) | 아리아드네의 실타래 |
| Esc | 일시정지 메뉴 / 메뉴에서 뒤로 | 미로 기반 |
| F5 / F9 | 저장 / 불러오기 (시작 화면에서는 메뉴의 이어하기) | 미로 기반 |

새 키가 필요하면 이 표에 추가하는 PR을 먼저 올린다.

- **SOR 모델러는 하나**를 같이 쓴다. 각자 맡은 SOR은 모델러로 만든 **데이터 파일**이다.
- 미로·플레이어 이동·충돌·카메라 기반 담당: **헤르메스의 신발 담당** (`MazeGame/`의 Game·Maze·Player·ItemModel·Ability·main, `Maps/`)

---

## 3. 소스 파일 추가 (중요)

**폴더에 `.cpp`/`.h` 파일을 넣기만 하면 자동으로 빌드에 포함된다.** (`Shared.props`)

| 폴더 | 포함되는 프로젝트 |
|---|---|
| `Common/` | SORModeler + MazeGame 둘 다 |
| `SORModeler/` (하위 폴더 포함) | SORModeler만 |
| `MazeGame/` (하위 폴더 포함) | MazeGame만 |

- ❌ Visual Studio의 **"추가 > 새 항목"을 쓰지 않는다.** `.vcxproj`에 줄이 추가돼 같은 파일이 두 번 들어가고, 팀원끼리 merge 충돌이 난다.
- ✅ 탐색기/VS Code에서 파일을 만들거나, VS 솔루션 탐색기 위쪽 **"모든 파일 표시"**에서 폴더에 만든다. 새 파일이 안 보이면 솔루션을 다시 연다.
- `.vcxproj`, `CG_Final.slnx`, `Shared.props`는 **팀 합의 후에만** 고친다.
- 소스 인코딩: **UTF-8 (BOM)** — `.editorconfig`가 VS에서 자동 적용. 한글 주석 OK.

---

## 4. Git 작업 순서 (GitHub Flow)

**main은 항상 빌드되는 상태. main에 직접 push 금지. 모든 작업은 브랜치 → PR → 검사 통과 → merge.** 승인은 필수가 아니지만 **공용 파일을 바꾸면 팀원 1명에게 확인받는다.**

```
git switch main
git pull                                  # ① 최신 main 받기
git switch -c feature/hermes-dash         # ② 내 브랜치
# ... 작업, 빌드 확인 ...
git add <파일>
git commit -m "[Game] 대쉬 이동 추가"      # ③ 작게 자주 커밋
git push -u origin feature/hermes-dash    # ④ 브랜치 push
# ⑤ Pull Request 만들기 → build·rules 검사 통과 → Merge
git switch main && git pull               # ⑥ merge 후 최신화
git branch -d feature/hermes-dash         #    끝난 브랜치 삭제
```

### 브랜치 이름
- 기능: `feature/<내용>` (예: `feature/sor-modeler`, `feature/hermes-dash`, `feature/maze-collision`)
- 버그: `fix/<내용>` · 설정/문서: `setup/<내용>`
- **담당이 드러나게** 짓는다 (`feature/test` 같은 이름 금지).

### 커밋 메시지
`[영역] 한 일` — 영역: `Setup` `Common` `SOR` `Game` `Model` `Docs`
- `[SOR] 프로파일 점 드래그 편집`
- `[Game] 벽 충돌 처리`
- `[Model] hermes_sole.dat 추가`

### 하지 말 것
- ❌ main에 직접 push, `git push --force`
- ❌ 빌드 결과물(`Bin/`, `Build/`, `.vs/`, exe, obj) 커밋 — `.gitignore`가 막음
- ❌ 남의 담당 파일을 말없이 수정 → PR 댓글/단톡으로 먼저 말하기
- ❌ 개인정보, 개인 메모 커밋 → 개인 메모는 `CLAUDE.local.md` (git 제외). 루트의 `CLAUDE.md`·`AGENTS.md`는 팀 공용 AI 안내라 커밋됨
- ❌ 며칠씩 커밋 없이 쌓아 두기 → 충돌 커짐. 작업 중에도 `git merge main`으로 자주 최신화

### PR 올릴 때
- 무엇을 했는지 / 어떻게 확인했는지(빌드·실행) / AI를 썼다면 무엇을 시켰는지 적는다. (PR 양식이 자동으로 채워짐)
- **Debug | x86 빌드가 되는 상태**로만 PR을 올린다.
- 공용 파일(`Common/`, `SORModeler/`, `Shared.props`, `.vcxproj`, `CG_Final.slnx`, `.github/`, 규칙 문서)을 바꾸면 **리뷰어 1명을 지정**한다. 자기 담당 파일만 바꾸면 지정하지 않아도 된다. 알림은 GitHub이 보내므로 카톡은 급할 때·회의가 필요할 때만.

### 자동 빌드 검사 (CI)
- PR을 올리거나 main이 바뀌면 GitHub 서버가 자동으로 **Debug | x86 빌드**를 해 본다 (`.github/workflows/build.yml`).
- PR 화면 아래 체크가 ✅ 이면 빌드 통과, ❌ 이면 **merge 금지** → "Details"에서 오류 확인 후 내 브랜치에서 고쳐 다시 push.
- 아직 `.cpp`가 없는 프로젝트는 임시 코드로 빌드 환경만 점검한다.

### 자동 규칙 검사
- PR마다 `.github/scripts/pr_rules.sh`가 실행된다. main의 검사가 쓰이므로 예전에 만든 브랜치에도 적용된다.
- **실패:** 모델을 올리면서 `docs/ai-log/<담당>.md`가 없음, 개인 메모(`*.local.md`)가 들어감 → 고쳐서 다시 push
- **경고:** main 최신 아님, 커밋 메일 공개, 공용 파일 변경 → 내용을 읽고 사용자에게 알린다

---

## 4-1. GitHub CLI(`gh`)로 PR 진행 — AI가 그대로 실행 가능

**처음 한 번:** `winget install GitHub.cli` → 터미널 새로 열고 `gh auth login` (GitHub.com → HTTPS → 브라우저 로그인)

| 하는 일 | 명령 |
|---|---|
| PR 만들기 (공용 파일이면 리뷰어 지정) | `gh pr create --base main --title "[Model] 등불 설계서" --reviewer <팀원 GitHub 아이디>` |
| 열린 PR 목록 | `gh pr list` |
| 리뷰 요청받은 PR 보기 | `gh pr status` |
| 남의 PR 받아서 빌드해 보기 | `gh pr checkout <번호>` |
| 바뀐 내용 보기 | `gh pr diff <번호>` |
| 승인 | `gh pr review <번호> --approve --body "빌드·실행 확인했어요"` |
| 수정 요청 | `gh pr review <번호> --request-changes --body "무엇을 고쳐 주세요"` |
| CI 결과 보기 | `gh pr checks <번호>` |
| merge (build·rules ✅ 후, 공용 파일은 확인도 받은 뒤) | `gh pr merge <번호> --merge --delete-branch` |
| merge 후 최신화 | `git switch main && git pull` |

- **자기 담당 파일만 바꾼 PR**은 검사가 통과하면 올린 사람이 merge해도 된다. **공용 파일을 바꾼 PR**은 팀원 1명이 확인한 뒤 merge한다.
- AI에게 맡길 때도 승인·merge는 **사용자가 확인한 뒤에만** 실행하게 한다.

### 알림 받기
- GitHub 저장소 오른쪽 위 **Watch → All Activity** (또는 Participating and @mentions)
- GitHub 모바일 앱 설치 → 리뷰 요청·댓글 알림이 바로 옴

---

## 5. 모델 파일 형식 · 좌표 규칙 (⚠️ 제안 — 팀 회의에서 확정)

### `.dat` (텍스트, Mesh 1개)
```
# 주석
VERTEX = n
x y z            ← n줄 (회전된 정점)
NORMAL = n
nx ny nz         ← n줄 (정점 normal, 단위 벡터)
FACE = m
i0 i1 i2         ← m줄 (삼각형 index, 0부터)
```
- 저장·불러오기 코드는 `Common/`에 두고 **모델러와 게임이 같은 코드**를 쓴다.

### 좌표 규칙
- 회전축: **Y축**, 프로파일은 x ≥ 0 (반지름), y = 높이
- 바닥: **y = 0**, 크기: 높이 **≈ 1** (게임에서 scale로 조절)
- 삼각형: 바깥에서 볼 때 **반시계(CCW)**
- 부품 여러 개짜리 아이템: 부품별 `.dat` + 조립 파일 `Models/<아이템>.item` (형식: `MazeGame/ItemModel.h`, 2-2 참고)

---

## 6. AI 사용 규칙

- 과제상 **생성형 AI 사용은 허용**, 단 보고서에 **AI 활용 및 문제 해결 요약**이 필수 (평가 10점).
- 각자 **AI 사용 내역을 두 곳에 기록**한다.

| | 로컬 원본 | 발표용 요약 |
|---|---|---|
| 파일 | 저장소 루트 `AI_LOG.local.md` (git 제외) | `docs/ai-log/<담당>.md` (`_TEMPLATE.md` 복사) |
| 언제 | 작업을 마칠 때마다 한 줄 | 모델·기능 PR을 올릴 때 |
| 내용 | 날짜 / 담당 / 사용한 AI / AI가 한 일 / 검증·직접 한 일 | 문제 해결 사례 2~3개, 원리 설명 준비 |
| 공개 | 내 PC에만 있음 | **공개** — 이름·학번·이메일, 대화 원문을 쓰지 않는다 |

- 로컬 원본은 저장소 폴더를 지우거나 다시 clone하기 전에 **따로 복사해 둔다.** 이미 쓰던 개인 기록 파일이 있으면 그것을 써도 된다.
- **실제로 한 일만 적는다.** AI는 사용자가 한 일을 추측해서 쓰지 않는다. AI의 실수와 고친 과정도 적는다.
- AI가 만든 코드도 **내가 설명할 수 있어야** 한다 (시연은 개별 구술 평가).
- AI에게 시킬 때: 이 파일을 먼저 읽히고, **자기 담당 폴더·파일만** 고치게 하고, main에 직접 push하지 않게 한다.

---

## 7. 제출 (2026-12-09 자정 / 시연 12-10)

- `Report.pdf`: 표지·목차 제외 10장 이내, **AI 활용 및 문제 해결 요약 / 팀원별 담당 기능** 필수
- `Program.zip`: `Source/`(cpp, h) + `Bin/`(exe + dll + Models) — Debug/Release 폴더 통째로 넣으면 감점
