// 헤르메스의 신발 능력: 기본 이동속도 증가 + Shift 대쉬 (가시 구덩이를 넘는다)
// 사양: docs/items/hermes-shoes.md 4절
#include <GL/freeglut.h>
#include <algorithm>
#include <cmath>
#include "Ability.h"
#include "TextRender.h"
#include "Hud.h"
#include "Game.h"
#include "Sound.h"

namespace {
const float kSpeedBonus   = 1.25f;   // 신발을 받은 뒤 기본 이동속도 ×1.25
const float kDashTime     = 0.21f;   // 대쉬 지속 시간 (초)
const float kDashSpeed    = 4.0f;    // 대쉬 중 속도 = 기본 속도 × 4  → 4.25 × 4 × 0.21 ≈ 3.6 이동 (구덩이 2.0 + 양쪽 몸 반지름 0.3 = 최소 2.6 + 여유)
const float kCooldown     = 1.5f;    // 다시 쓸 수 있을 때까지 (초)
const float kFovBoost     = 12.0f;   // 대쉬 중 시야각을 넓혀 속도감을 준다

float dashLeft = 0, cooldown = 0;
float dirX = 0, dirZ = -1;

void OnUnlock(World& w)
{
    w.player.speed *= kSpeedBonus;
    dashLeft = cooldown = 0;
    w.game.ShowMessage("헤르메스의 신발이 힘을 되찾아 발걸음이 빨라졌습니다.\n가시 구덩이 앞에서 Shift를 눌러 건너편까지 돌진하세요.", 6.0f);
}

void OnSpecial(World& w, int key)
{
    if (key != GLUT_KEY_SHIFT_L && key != GLUT_KEY_SHIFT_R) return;
    if (dashLeft > 0 || cooldown > 0) return;
    w.player.Forward(dirX, dirZ);         // 바라보는 방향으로
    dashLeft = kDashTime;
    cooldown = kCooldown;
    Sound::Play("dash", 0.8f);
}

void Update(World& w)
{
    if (cooldown > 0) cooldown = std::max(0.0f, cooldown - w.dt);
    if (dashLeft > 0) {
        const float t = std::min(dashLeft, w.dt);
        dashLeft -= t;
        // 대쉬 중에만 가시 구덩이를 지나갈 수 있다. 빠르게 움직여도 Player::Move가 작은 단계로 나눠
        // 벽을 검사하므로 벽을 뚫지 않는다 (터널링 방지)
        w.maze.pitsPassable = true;
        const float d = w.player.speed * kDashSpeed * t;
        w.player.Move(w.maze, dirX * d, dirZ * d);
        w.maze.pitsPassable = dashLeft > 0;
    }
    // 시야각: 대쉬하면 넓어졌다가 부드럽게 돌아온다
    const float target = w.player.fovBase + (dashLeft > 0 ? kFovBoost : 0.0f);   // 기본값은 설정의 시야각
    w.player.fov += (target - w.player.fov) * std::min(1.0f, w.dt * 12.0f);
}

// 화면 오른쪽 아래 대쉬 게이지 (차면 사용 가능)
// 화면 오른쪽 아래 원형 게이지: 쿨타임 동안 시계 방향으로 차오르고, 다 차면 테두리가 빛난다
void DrawHud(World& wd, int w, int)
{
    static const float gold[3] = { 1.0f, 0.78f, 0.32f };
    const float fill = 1.0f - cooldown / kCooldown;
    const float k = Hud::K();                                    // 화면 배율 (높이 720 기준)
    Hud::RadialGauge(w - 78 * k, 96 * k, 40 * k, fill, gold, fill >= 1.0f, "Shift", "돌진", wd.time, cooldown);
}

bool registered = RegisterAbility({ 'H', OnUnlock, Update, nullptr, OnSpecial, nullptr, DrawHud });
}
