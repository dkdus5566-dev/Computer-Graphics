// 플레이 화면 HUD 공용 그리기 도우미 (설명은 Hud.h)
#include "Hud.h"
#include "TextRender.h"
#include <GL/freeglut.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace {
const float kBronze[3] = { 0.80f, 0.62f, 0.32f };
const float kPi = 3.14159265f;

std::vector<std::string> Lines(const std::string& s)
{
    std::vector<std::string> out; size_t start = 0;
    while (start <= s.size()) { size_t e = s.find('\n', start); if (e == std::string::npos) e = s.size(); out.push_back(s.substr(start, e - start)); start = e + 1; }
    return out;
}
}

namespace Hud {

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
    glColor4f(0.92f, 0.86f, 0.72f, 0.95f);                     // 키 윗면
    glBegin(GL_QUADS); glVertex2f(x, y + 3); glVertex2f(x + w, y + 3); glVertex2f(x + w, y + size); glVertex2f(x, y + size); glEnd();
    glColor4f(0.55f, 0.45f, 0.30f, 0.95f);                     // 키 아래 두께
    glBegin(GL_QUADS); glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + 3); glVertex2f(x, y + 3); glEnd();
    TextRender::Draw(key, x + w / 2, y + size * 0.22f, size * 0.58f, 0.12f, 0.09f, 0.06f, 1.0f, 1, true);
    return w;
}

void KeyHint(float cx, float y, const std::string& key, const std::string& text)
{
    const float size = 26, gap = 10, textW = TextRender::Width(text, 21);
    const float badgeW = std::max(size, TextRender::Width(key, size * 0.58f, true) + size * 0.6f);
    const float total = badgeW + gap + textW, x = cx - total / 2;
    Panel(x - 14, y - 9, total + 28, size + 18, 0.6f);
    KeyBadge(x, y, key, size);
    TextRender::Draw(text, x + badgeW + gap, y + 3, 21, 0.96f, 0.92f, 0.82f);
}

void RadialGauge(float cx, float cy, float r, float fill, const float rgb[3], bool ready, const std::string& key, const std::string& label, float time)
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
        for (int i = 0; i <= seg; ++i) { float a = kPi / 2 - fill * 2 * kPi * i / seg; glVertex2f(cx + (r - 3) * std::cos(a), cy + (r - 3) * std::sin(a)); }
        glEnd();
    }
    const float pulse = ready ? 0.65f + 0.35f * std::sin(time * 4.0f) : 0.45f;
    glColor4f(rgb[0] * pulse + 0.2f, rgb[1] * pulse + 0.2f, rgb[2] * pulse + 0.2f, 0.95f); Ring(cx, cy, r - 2, r + 1);
    glColor4f(kBronze[0], kBronze[1], kBronze[2], 0.9f); Ring(cx, cy, r + 1, r + 3);
    const float ks = key.size() > 1 ? 15.0f : 22.0f;
    TextRender::Draw(key, cx, cy - ks * 0.55f, ks, ready ? 1.0f : 0.7f, ready ? 0.95f : 0.68f, ready ? 0.85f : 0.62f, 1.0f, 1, true);
    TextRender::Draw(label, cx, cy - r - 24, 15, 0.92f, 0.86f, 0.72f, 0.95f, 1);
}

void Dialog(int w, int h, const std::string& speaker, const std::string& text, float alpha)
{
    if (alpha <= 0) return;
    const std::vector<std::string> lines = Lines(text);
    const float size = 21, lineH = 31;
    float textW = 0; for (const std::string& l : lines) textW = std::max(textW, TextRender::Width(l, size));
    const float bw = std::min(std::max(textW + 80.0f, 520.0f), w - 60.0f), bh = lines.size() * lineH + 34;
    const float x = (w - bw) / 2, y = 54;
    Panel(x, y, bw, bh, 0.78f * alpha);
    if (!speaker.empty()) {                                   // 화자 이름표: 패널 왼쪽 위에 걸친 작은 패널
        const float sw = TextRender::Width(speaker, 17, true) + 30;
        Panel(x + 22, y + bh - 14, sw, 30, 0.92f * alpha);
        TextRender::Draw(speaker, x + 37, y + bh - 6, 17, 0.96f, 0.78f, 0.42f, alpha, 0, true);
    }
    float ty = y + bh - 22 - lineH + 6;
    for (const std::string& l : lines) { TextRender::Draw(l, w / 2.0f, ty, size, 0.97f, 0.94f, 0.86f, alpha, 1); ty -= lineH; }
}

}
