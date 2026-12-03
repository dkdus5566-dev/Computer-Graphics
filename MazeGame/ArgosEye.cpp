// 아르고스의 눈 능력: Q를 누르면 선 자리에서 음파가 원으로 퍼진다.
//   - 옅은 파란 고리가 바닥을 따라 퍼지고, 고리가 아직 줍지 않은 유물이나 미노타우르스에 닿으면
//     그 대상이 벽 너머로 파란 실루엣 + 바닥 표시로 잠시 보인다.
//   - 쓰는 동안(kDuration)은 투시(w.xray)도 켜져 가짜 벽이 보이고 지나갈 수 있다 (미궁 진행에 필요).
// 기본 버전 (미로 기반 담당이 동작 확인용으로 작성). 아르고스 담당이 자유롭게 고치고 늘린다.
#include <GL/freeglut.h>
#include <algorithm>
#include <cmath>
#include <map>
#include "Ability.h"
#include "TextRender.h"
#include "Hud.h"
#include "Game.h"

namespace {
const float kDuration = 5.0f;    // 투시(가짜 벽) 지속 시간 (초)
const float kCooldown = 8.0f;    // 다시 쓸 수 있을 때까지 (초, 사용 시작부터)
const float kWaveSpeed = 10.0f;  // 음파가 퍼지는 속도 (월드 단위/초, 한 칸 = 2)
const float kWaveMax = 22.0f;    // 음파가 닿는 최대 반지름 (약 11칸)
const float kPingTime = 4.0f;    // 음파에 닿은 대상을 보여 주는 시간 (초)
const float kBlue[3] = { 0.55f, 0.80f, 1.0f };
const float kPi = 3.14159265f;

float active = 0, cooldown = 0;
bool  waving = false;            // 음파가 퍼지는 중
float waveX = 0, waveZ = 0, waveR = 0;
std::map<char, float> pings;     // 대상('M' 또는 아이템 글자) → 남은 표시 시간

// 음파가 닿을 수 있는 대상 목록: 아직 지도 위에 있는 아이템 + 미노타우르스
template <class F> void ForEachTarget(Game& g, F f)
{
    for (char c : { 'L', 'H', 'A', 'T' }) {
        float x, z;
        if (g.ItemPosition(c, x, z) && !g.IsCarried(c) && !g.IsDelivered(c)) f(c, x, z);
    }
    float x, z;
    if (g.MinotaurPosition(x, z)) f('M', x, z);
}

void OnUnlock(World& w)
{
    active = cooldown = 0; waving = false; pings.clear();
    w.game.ShowMessage("아르고스의 눈이 다시 빛납니다.\nQ를 누르면 음파가 퍼져 벽 너머의 유물과 미노타우르스를 비춥니다.\n그동안 가짜 벽도 통과할 수 있습니다.", 6.0f);
}

void OnKey(World& w, unsigned char key)
{
    if (key != 'q' || cooldown > 0) return;
    active = kDuration;
    cooldown = kCooldown;
    w.xray = true;
    waving = true; waveX = w.player.x; waveZ = w.player.z; waveR = 0;   // 사용한 자리에서 시작 (플레이어가 움직여도 중심은 그대로)
}

void Update(World& w)
{
    if (cooldown > 0) cooldown = std::max(0.0f, cooldown - w.dt);
    if (active > 0) {
        active = std::max(0.0f, active - w.dt);
        w.xray = active > 0;
    }
    for (auto& p : pings) p.second = std::max(0.0f, p.second - w.dt);
    if (waving) {
        // 이번 프레임에 고리가 지나간 거리 (prev, next]에 있는 대상 = 방금 음파가 닿은 대상
        const float prev = waveR, next = std::min(kWaveMax, waveR + kWaveSpeed * w.dt);
        ForEachTarget(w.game, [&](char c, float x, float z) {
            const float d = std::hypot(x - waveX, z - waveZ);
            if (d > prev && d <= next) pings[c] = kPingTime;
        });
        waveR = next;
        if (waveR >= kWaveMax) waving = false;
    }
}

// 바닥과 평행한 고리 띠 (반지름 r0~r1, 높이 y)
void FloorRing(float cx, float cz, float r0, float r1, float y, float a)
{
    glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= 96; ++i) {
        const float t = i * 2 * kPi / 96, c = std::cos(t), s = std::sin(t);
        glColor4f(kBlue[0], kBlue[1], kBlue[2], 0);     glVertex3f(cx + r0 * c, y, cz + r0 * s);   // 안쪽은 투명 → 부드러운 가장자리
        glColor4f(kBlue[0], kBlue[1], kBlue[2], a);     glVertex3f(cx + r1 * c, y, cz + r1 * s);
    }
    glEnd();
}

// 세워진 원통 띠: 아래가 진하고 위로 갈수록 사라지는 음파의 벽
void WaveWall(float cx, float cz, float r, float h, float a)
{
    glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= 96; ++i) {
        const float t = i * 2 * kPi / 96, x = cx + r * std::cos(t), z = cz + r * std::sin(t);
        glColor4f(kBlue[0], kBlue[1], kBlue[2], a); glVertex3f(x, 0.02f, z);
        glColor4f(kBlue[0], kBlue[1], kBlue[2], 0); glVertex3f(x, h, z);
    }
    glEnd();
}

// 3D 장면 맨 위: 음파 고리 + 닿은 대상의 실루엣
void DrawOverlay(World& w)
{
    glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_FOG); glDisable(GL_TEXTURE_2D); glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE);   // 더하기 혼합: 겹치면 밝아지는 빛
    glDepthMask(GL_FALSE);
    if (waving) {
        // 고리는 깊이 검사를 켜 벽에 가려지게 → 통로를 따라 퍼지는 것처럼 보인다. 멀리 갈수록 옅어진다
        glEnable(GL_DEPTH_TEST);
        const float fade = 1.0f - waveR / kWaveMax;
        FloorRing(waveX, waveZ, std::max(0.0f, waveR - 0.9f), waveR, 0.03f, 0.6f * fade);
        WaveWall(waveX, waveZ, waveR, 1.3f, 0.28f * fade);
        if (waveR > 2.5f) FloorRing(waveX, waveZ, waveR - 2.9f, waveR - 2.3f, 0.03f, 0.18f * fade);   // 뒤따르는 옅은 고리
    }
    // 닿은 대상: 벽을 뚫고 실루엣 + 바닥의 고동치는 표시. 마지막 1초에 서서히 사라진다
    for (const auto& p : pings) {
        if (p.second <= 0) continue;
        float x, z; bool found = false;
        ForEachTarget(w.game, [&](char c, float tx, float tz) { if (c == p.first) { x = tx; z = tz; found = true; } });
        if (!found) continue;                               // 그사이 주운 유물은 표시하지 않는다
        const float a = std::min(1.0f, p.second) * 0.28f;   // 부품이 겹치면 더해져 밝아지므로 옅게
        w.game.DrawSilhouette(p.first, kBlue[0] * a, kBlue[1] * a, kBlue[2] * a);
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDepthMask(GL_FALSE);
        const float pulse = std::fmod(w.time * 1.2f, 1.0f);   // 1초마다 퍼지는 작은 고리
        FloorRing(x, z, 0.2f + 0.8f * pulse, 0.35f + 0.8f * pulse, 0.03f, a * (1 - pulse));
        FloorRing(x, z, 0.45f, 0.6f, 0.03f, a * 0.8f);
    }
    glPopAttrib();
}

// 화면 오른쪽 아래(돌진 게이지 왼쪽) 원형 게이지: 쓰는 동안 남은 시간이 줄고, 쿨타임 동안 다시 차오른다
void DrawHud(World& wd, int w, int)
{
    const bool on = active > 0;
    const float fill = on ? active / kDuration : 1.0f - cooldown / kCooldown;
    const float k = Hud::K();                                    // 화면 배율 (높이 720 기준)
    Hud::RadialGauge(w - 196 * k, 96 * k, 40 * k, fill, kBlue, on || fill >= 1.0f, "Q", on ? "음파 중" : "음파", wd.time);
}

Ability MakeAbility()
{
    Ability a{ 'A', OnUnlock, Update, OnKey, nullptr, nullptr, DrawHud };
    a.drawOverlay = DrawOverlay;
    return a;
}
bool registered = RegisterAbility(MakeAbility());
}

// 시험·다른 능력용: 대상('M' 또는 아이템 글자)이 음파로 표시되고 있으면 남은 시간, 아니면 0
float ArgosEyePingTime(char target)
{
    auto it = pings.find(target);
    return it == pings.end() ? 0.0f : it->second;
}
