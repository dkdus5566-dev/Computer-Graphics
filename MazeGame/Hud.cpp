// 플레이 화면 HUD 공용 그리기 도우미 (설명은 Hud.h)
#include "Hud.h"
#include "TextRender.h"
#include <GL/freeglut.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
const float kBronze[3] = { 0.80f, 0.62f, 0.32f };
const float kPi = 3.14159265f;
float gScale = 1.0f;

std::vector<std::string> Lines(const std::string& s)
{
    std::vector<std::string> out; size_t start = 0;
    while (start <= s.size()) { size_t e = s.find('\n', start); if (e == std::string::npos) e = s.size(); out.push_back(s.substr(start, e - start)); start = e + 1; }
    return out;
}
}

namespace Hud {

void  SetScale(float k) { gScale = k; }
float K() { return gScale; }

void Disc(float cx, float cy, float r, int seg)
{
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= seg; ++i) { float a = i * 2 * kPi / seg; glVertex2f(cx + r * std::cos(a), cy + r * std::sin(a)); }
    glEnd();
}

void Ring(float cx, float cy, float r0, float r1, int seg)
{
    glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= seg; ++i) { float a = i * 2 * kPi / seg, c = std::cos(a), s = std::sin(a); glVertex2f(cx + r0 * c, cy + r0 * s); glVertex2f(cx + r1 * c, cy + r1 * s); }
    glEnd();
}

void Panel(float x, float y, float w, float h, float alpha)
{
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    // 바탕: 위가 조금 밝은 세로 그라데이션
    glBegin(GL_QUADS);
    glColor4f(0.04f, 0.03f, 0.025f, alpha); glVertex2f(x, y); glVertex2f(x + w, y);
    glColor4f(0.10f, 0.08f, 0.06f, alpha); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
    // 테두리: 바깥 어두운 선 + 안쪽 청동 선
    glLineWidth(2.0f);
    glColor4f(0, 0, 0, 0.8f * alpha / 0.72f);
    glBegin(GL_LINE_LOOP); glVertex2f(x - 1, y - 1); glVertex2f(x + w + 1, y - 1); glVertex2f(x + w + 1, y + h + 1); glVertex2f(x - 1, y + h + 1); glEnd();
    glLineWidth(1.0f);
    glColor4f(kBronze[0], kBronze[1], kBronze[2], 0.9f * alpha / 0.72f);
    glBegin(GL_LINE_LOOP); glVertex2f(x + 3, y + 3); glVertex2f(x + w - 3, y + 3); glVertex2f(x + w - 3, y + h - 3); glVertex2f(x + 3, y + h - 3); glEnd();
    // 네 모서리 마름모 장식
    const float d = 4;
    for (float cx : { x + 3, x + w - 3 })
        for (float cy : { y + 3, y + h - 3 }) {
            glBegin(GL_QUADS); glVertex2f(cx, cy - d); glVertex2f(cx + d, cy); glVertex2f(cx, cy + d); glVertex2f(cx - d, cy); glEnd();
        }
}

float KeyBadge(float x, float y, const std::string& key, float size)
{
    const float textW = TextRender::Width(key, size * 0.58f, true);
    const float w = std::max(size, textW + size * 0.6f);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    const float t = 3 * gScale;                                 // 키 두께
    glColor4f(0.92f, 0.86f, 0.72f, 0.95f);                     // 키 윗면
    glBegin(GL_QUADS); glVertex2f(x, y + t); glVertex2f(x + w, y + t); glVertex2f(x + w, y + size); glVertex2f(x, y + size); glEnd();
    glColor4f(0.55f, 0.45f, 0.30f, 0.95f);                     // 키 아래 두께
    glBegin(GL_QUADS); glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + t); glVertex2f(x, y + t); glEnd();
    TextRender::Draw(key, x + w / 2, y + size * 0.22f, size * 0.58f, 0.12f, 0.09f, 0.06f, 1.0f, 1, true);
    return w;
}

void KeyHint(float cx, float y, const std::string& key, const std::string& text)
{
    const float k = gScale, size = 34 * k, gap = 13 * k, textS = 26 * k, textW = TextRender::Width(text, textS);
    const float badgeW = std::max(size, TextRender::Width(key, size * 0.58f, true) + size * 0.6f);
    const float total = badgeW + gap + textW, x = cx - total / 2;
    Panel(x - 18 * k, y - 11 * k, total + 36 * k, size + 22 * k, 0.6f);
    KeyBadge(x, y, key, size);
    TextRender::Draw(text, x + badgeW + gap, y + 4 * k, textS, 0.96f, 0.92f, 0.82f);
}

void RadialGauge(float cx, float cy, float r, float fill, const float rgb[3], bool ready, const std::string& key, const std::string& label, float time,
                 float cooldownLeft, bool active)
{
    fill = std::clamp(fill, 0.0f, 1.0f);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.04f, 0.03f, 0.03f, 0.75f); Disc(cx, cy, r);
    // 시계 방향 채우기: 12시 방향에서 시작해 fill × 360° 만큼 부채꼴
    if (fill > 0) {
        glColor4f(rgb[0], rgb[1], rgb[2], ready ? 0.55f : 0.35f);
        glBegin(GL_TRIANGLE_FAN);
        glVertex2f(cx, cy);
        const int seg = std::max(2, (int)(48 * fill));
        for (int i = 0; i <= seg; ++i) { float a = kPi / 2 - fill * 2 * kPi * i / seg; glVertex2f(cx + (r - 3 * gScale) * std::cos(a), cy + (r - 3 * gScale) * std::sin(a)); }
        glEnd();
    }
    const float k = gScale;
    const bool cooling = cooldownLeft > 0 && !ready;
    if (cooling && fill < 1) {
        // 쿨타임: 아직 안 찬 부분(12시에서 시계 방향 fill 지점부터 다시 12시까지)을 회색으로 덮는다
        const float ri = r - 3 * k, a0 = kPi / 2 - fill * 2 * kPi;
        glColor4f(0.30f, 0.30f, 0.32f, 0.82f);
        glBegin(GL_TRIANGLE_FAN);
        glVertex2f(cx, cy);
        const int seg = std::max(2, (int)(48 * (1 - fill)));
        for (int i = 0; i <= seg; ++i) { float a = a0 - (1 - fill) * 2 * kPi * i / seg; glVertex2f(cx + ri * std::cos(a), cy + ri * std::sin(a)); }
        glEnd();
        // 걷히는 경계: 가운데에서 바깥으로 밝은 선
        glColor4f(0.95f, 0.95f, 0.95f, 0.85f);
        glLineWidth(std::max(1.0f, 1.5f * k));
        glBegin(GL_LINES); glVertex2f(cx, cy); glVertex2f(cx + ri * std::cos(a0), cy + ri * std::sin(a0)); glEnd();
        glLineWidth(1.0f);
    }
    const float pulse = ready ? 0.65f + 0.35f * std::sin(time * 4.0f) : 0.45f;
    if (cooling) glColor4f(0.55f, 0.55f, 0.58f, 0.95f);   // 쿨타임 중 테두리도 회색
    else glColor4f(rgb[0] * pulse + 0.2f, rgb[1] * pulse + 0.2f, rgb[2] * pulse + 0.2f, 0.95f);
    Ring(cx, cy, r - 2 * k, r + 1.5f * k);
    glColor4f(kBronze[0], kBronze[1], kBronze[2], 0.9f); Ring(cx, cy, r + 1.5f * k, r + 4 * k);
    if (active) {
        // 켜짐: 머리가 12시에서 시작해 1.25초에 한 바퀴 시계 방향으로 돌고, 뒤로 140°의 꼬리가 옅어진다.
        // 각도는 반시계가 +이므로 시계 방향 = 각도가 줄어드는 쪽, 꼬리 = 머리보다 큰 각도
        const float head = kPi / 2 - time * 2 * kPi / 1.25f, tailLen = kPi * 140 / 180;
        const float r0 = r - 5.0f * k, r1 = r + 6.0f * k;
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);                       // 더하기 혼합: 겹치면 밝아지는 빛
        glBegin(GL_TRIANGLE_STRIP);
        for (int i = 0; i <= 40; ++i) {
            const float u = i / 40.0f, a = head + tailLen * u, fade = (1 - u) * (1 - u);
            glColor4f(std::min(1.0f, rgb[0] + 0.45f), std::min(1.0f, rgb[1] + 0.45f), std::min(1.0f, rgb[2] + 0.45f), 0.95f * fade);
            glVertex2f(cx + r0 * std::cos(a), cy + r0 * std::sin(a));
            glVertex2f(cx + r1 * std::cos(a), cy + r1 * std::sin(a));
        }
        glEnd();
        // 꼬리 가운데 가는 흰 심 (빛 줄기가 또렷하게)
        glBegin(GL_TRIANGLE_STRIP);
        for (int i = 0; i <= 40; ++i) {
            const float u = i / 40.0f, a = head + tailLen * 0.7f * u, fade = 1 - u;
            glColor4f(1, 1, 1, 0.9f * fade);
            glVertex2f(cx + (r - 1.0f * k) * std::cos(a), cy + (r - 1.0f * k) * std::sin(a));
            glVertex2f(cx + (r + 2.0f * k) * std::cos(a), cy + (r + 2.0f * k) * std::sin(a));
        }
        glEnd();
        // 머리: 작은 흰 빛 (가운데 진하고 가장자리 투명)
        const float hx = cx + (r + 0.5f * k) * std::cos(head), hy = cy + (r + 0.5f * k) * std::sin(head), hr = 9 * k;
        glBegin(GL_TRIANGLE_FAN);
        glColor4f(1, 1, 1, 0.95f); glVertex2f(hx, hy);
        glColor4f(rgb[0], rgb[1], rgb[2], 0);
        for (int i = 0; i <= 16; ++i) { const float a = i * 2 * kPi / 16; glVertex2f(hx + hr * std::cos(a), hy + hr * std::sin(a)); }
        glEnd();
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    if (cooling) {   // 가운데: 남은 초
        char buf[16];
        if (cooldownLeft >= 1.0f) std::snprintf(buf, sizeof buf, "%d", (int)std::ceil(cooldownLeft));
        else std::snprintf(buf, sizeof buf, "%.1f", cooldownLeft);
        const float ns = 30 * k;
        TextRender::Draw(buf, cx, cy - ns * 0.55f, ns, 1.0f, 1.0f, 1.0f, 1.0f, 1, true);
    } else {
        const float ks = (key.size() > 1 ? 19.0f : 28.0f) * k;
        TextRender::Draw(key, cx, cy - ks * 0.55f, ks, ready ? 1.0f : 0.7f, ready ? 0.95f : 0.68f, ready ? 0.85f : 0.62f, 1.0f, 1, true);
    }
    TextRender::Draw(label, cx, cy - r - 28 * k, 19 * k, 0.92f, 0.86f, 0.72f, 0.95f, 1);
}

void Dialog(int w, int h, const std::string& speaker, const std::string& text, float alpha)
{
    if (alpha <= 0) return;
    const std::vector<std::string> lines = Lines(text);
    const float k = gScale, size = 26 * k, lineH = 38 * k;
    float textW = 0; for (const std::string& l : lines) textW = std::max(textW, TextRender::Width(l, size));
    const float bw = std::min(std::max(textW + 100 * k, 640 * k), w - 60.0f), bh = lines.size() * lineH + 42 * k;
    const float x = (w - bw) / 2, y = 58 * k;
    Panel(x, y, bw, bh, 0.78f * alpha);
    if (!speaker.empty()) {                                   // 화자 이름표: 패널 왼쪽 위에 걸친 작은 패널
        const float ss = 21 * k, sw = TextRender::Width(speaker, ss, true) + 36 * k;
        Panel(x + 26 * k, y + bh - 17 * k, sw, 37 * k, 0.92f * alpha);
        TextRender::Draw(speaker, x + 44 * k, y + bh - 8 * k, ss, 0.96f, 0.78f, 0.42f, alpha, 0, true);
    }
    float ty = y + bh - 27 * k - lineH + 7 * k;
    for (const std::string& l : lines) { TextRender::Draw(l, w / 2.0f, ty, size, 0.97f, 0.94f, 0.86f, alpha, 1); ty -= lineH; }
}

}
