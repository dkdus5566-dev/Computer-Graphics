// 아르고스의 눈 능력: Q를 누르면 일정 시간 투시 (가짜 벽이 보이고 지나갈 수 있으며, 남은 아이템이 벽 너머로 빛난다)
// 기본 버전 (미로 기반 담당이 동작 확인용으로 작성). 아르고스 담당이 자유롭게 고치고 늘린다.
//   투시 효과 자체(가짜 벽 표시·통과, 아이템 발광)는 미로 기반에 있다. 여기서는 w.xray를 켜고 끄기만 한다.
#include <GL/freeglut.h>
#include <algorithm>
#include "Ability.h"
#include "TextRender.h"
#include "Hud.h"
#include "Game.h"

namespace {
const float kDuration = 5.0f;    // 투시 지속 시간 (초)
const float kCooldown = 8.0f;    // 다시 쓸 수 있을 때까지 (초, 사용 시작부터)

float active = 0, cooldown = 0;

void OnUnlock(World& w)
{
    active = cooldown = 0;
    w.game.ShowMessage("아르고스의 눈이 다시 빛납니다.\nQ를 누르면 잠시 벽 너머가 보입니다. 그동안 가짜 벽을 통과할 수 있습니다.", 5.0f);
}

void OnKey(World& w, unsigned char key)
{
    if (key != 'q' || cooldown > 0) return;
    active = kDuration;
    cooldown = kCooldown;
    w.xray = true;
}

void Update(World& w)
{
    if (cooldown > 0) cooldown = std::max(0.0f, cooldown - w.dt);
    if (active > 0) {
        active = std::max(0.0f, active - w.dt);
        w.xray = active > 0;
    }
}

// 화면 오른쪽 아래, 대쉬 게이지 위: 투시 남은 시간 / 충전
// 화면 오른쪽 아래(돌진 게이지 왼쪽) 원형 게이지: 투시 중에는 남은 시간이 줄고, 쿨타임 동안 다시 차오른다
void DrawHud(World& wd, int w, int)
{
    static const float blue[3] = { 0.45f, 0.75f, 1.0f };
    const bool on = active > 0;
    const float fill = on ? active / kDuration : 1.0f - cooldown / kCooldown;
    const float k = Hud::K();                                    // 화면 배율 (높이 720 기준)
    Hud::RadialGauge(w - 196 * k, 96 * k, 40 * k, fill, blue, on || fill >= 1.0f, "Q", on ? "투시 중" : "투시", wd.time);
}

bool registered = RegisterAbility({ 'A', OnUnlock, Update, OnKey, nullptr, nullptr, DrawHud });
}
