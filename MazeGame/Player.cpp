#include "Player.h"
#include "Maze.h"
#include <GL/freeglut.h>
#include <algorithm>
#include <cmath>

static float Rad(float deg) { return deg * (float)M_PI / 180.0f; }

void Player::Forward(float& dx, float& dz) const
{
    dx = std::sin(Rad(yaw));
    dz = -std::cos(Rad(yaw));
}

void Player::Move(const Maze& maze, float dx, float dz)
{
    const float maxStep = radius * 0.5f;                   // 한 단계에 반지름의 절반까지만
    const float dist = std::sqrt(dx * dx + dz * dz);
    const int steps = (int)std::ceil(dist / maxStep);
    for (int i = 0; i < steps; ++i) {
        const float sx = dx / steps, sz = dz / steps;
        if (!maze.Collides(x + sx, z, radius)) x += sx;   // x축 먼저
        if (!maze.Collides(x, z + sz, radius)) z += sz;   // 그다음 z축
    }
}

namespace {
const float kStride = 1.1f;       // 한 걸음 거리 (월드 단위, 반 칸)
const float kBobUp = 0.028f;      // 위아래 흔들림 크기
const float kBobSide = 0.015f;    // 좌우 흔들림 크기
const float kBobRoll = 0.3f;      // 고개 기울기 (도)
const float kWalkSpeed = 3.4f;    // 이 속도에서 세기 1
}

void Player::UpdateBob(float dist, float dt)
{
    if (!bobEnabled) { bobAmount = 0; return; }   // 설정에서 끄면 바로 멈춘다
    if (dt <= 0) return;
    // 목표 세기: 걷는 속도 / 기본 속도. 대쉬처럼 아주 빨라도 1.4배까지만 (멀미 방지)
    const float target = std::min(dist / dt / kWalkSpeed, 1.4f);
    bobAmount += (target - bobAmount) * std::min(1.0f, dt / 0.15f);   // 약 0.15초에 걸쳐 따라간다
    bobPhase = std::fmod(bobPhase + dist * (float)M_PI / kStride, 2 * (float)M_PI);
}

void Player::BobOffset(float& dy, float& side, float& roll) const
{
    // 위아래: |sin φ| → 한 걸음마다 한 번 튀고, 발이 닿는 순간(0)이 뾰족하게 가장 낮다.
    //   평균(2/π ≈ 0.64)을 빼 눈높이가 평균적으로 그대로 있게 한다.
    // 좌우·기울기: sin φ → 두 걸음(왼발·오른발)에 한 번. 무게가 양발로 옮겨 가는 느낌
    const float s = std::sin(bobPhase);
    dy = kBobUp * bobAmount * (std::fabs(s) - 0.64f);
    side = kBobSide * bobAmount * s;
    roll = kBobRoll * bobAmount * s;
}

void Player::ApplyCamera() const
{
    // 시선 벡터: yaw로 수평 방향, pitch로 위아래
    const float cp = std::cos(Rad(pitch));
    const float lx = std::sin(Rad(yaw)) * cp, ly = std::sin(Rad(pitch)), lz = -std::cos(Rad(yaw)) * cp;
    // 헤드 밥: 눈과 바라보는 점을 같이 옮겨 시선 방향은 그대로 두고,
    // 위쪽 벡터를 오른쪽 (cos yaw, 0, sin yaw)으로 살짝 기울여 고개를 갸웃한다
    float dy, side, roll; BobOffset(dy, side, roll);
    const float rx = std::cos(Rad(yaw)), rz = std::sin(Rad(yaw));
    const float ex = x + rx * side, ey = eyeHeight + dy, ez = z + rz * side;
    const float sr = std::sin(Rad(roll)), cr = std::cos(Rad(roll));
    gluLookAt(ex, ey, ez, ex + lx, ey + ly, ez + lz, rx * sr, cr, rz * sr);
}
