// 메뉴 화면 그리기 (설명은 Menu.h)
#include "Menu.h"
#include "Hud.h"
#include "TextRender.h"
#include <GL/freeglut.h>
#include <algorithm>

namespace {
const float kTitleSize = 34, kBodySize = 19, kRowSize = 23, kFootSize = 15;
const float kRowH = 46, kPad = 34;

int LineCount(const std::string& s) { return s.empty() ? 0 : 1 + (int)std::count(s.begin(), s.end(), '\n'); }

// 설정 값 양옆의 작은 삼각형 (글꼴에 없는 기호 대신 직접 그린다)
void Arrow(float cx, float cy, float dir, float a)
{
    glColor4f(0.95f, 0.78f, 0.42f, a);
    glBegin(GL_TRIANGLES);
    glVertex2f(cx + 6 * dir, cy); glVertex2f(cx - 5 * dir, cy + 7); glVertex2f(cx - 5 * dir, cy - 7);
    glEnd();
}
}

namespace Menu {

void Dim(int w, int h, float alpha)
{
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0, 0, 0, alpha);
    glBegin(GL_QUADS); glVertex2f(0, 0); glVertex2f((float)w, 0); glVertex2f((float)w, (float)h); glVertex2f(0, (float)h); glEnd();
}

Layout Draw(int w, int h, const std::string& title, const std::string& body,
            const std::vector<Entry>& entries, int selected, const std::string& footer, float cy)
{
    // 폭: 가장 긴 글자에 맞추되 420 ~ 화면−60
    float contentW = TextRender::Width(title, kTitleSize, true);
    size_t start = 0;
    while (start <= body.size() && !body.empty()) {
        size_t e = body.find('\n', start); if (e == std::string::npos) e = body.size();
        contentW = std::max(contentW, TextRender::Width(body.substr(start, e - start), kBodySize));
        start = e + 1;
    }
    for (const Entry& en : entries)
        contentW = std::max(contentW, TextRender::Width(en.label, kRowSize) + (en.value.empty() ? 0 : 250.0f));   // 설정 항목: 이름 + ◀ 값 ▶ 자리
    const float pw = std::min(std::max(contentW + kPad * 2, 420.0f), w - 60.0f);

    const int bodyLines = LineCount(body);
    const float titleH = title.empty() ? 0.0f : 58.0f, bodyH = bodyLines ? bodyLines * 29.0f + 22 : 0, footH = footer.empty() ? 0 : 40.0f;
    const float ph = kPad + titleH + bodyH + entries.size() * kRowH + footH + kPad * 0.6f;
    if (cy < 0) cy = h / 2.0f;
    const float px = (w - pw) / 2, py = cy - ph / 2;
    Hud::Panel(px, py, pw, ph, 0.9f);

    float y = py + ph - kPad;
    if (!title.empty()) {
        y -= kTitleSize;
        TextRender::Draw(title, w / 2.0f, y, kTitleSize, 0.97f, 0.80f, 0.44f, 1, 1, true);
        // 제목 아래 가는 청동 선
        glColor4f(0.80f, 0.62f, 0.32f, 0.6f);
        glBegin(GL_QUADS); glVertex2f(px + kPad, y - 14); glVertex2f(px + pw - kPad, y - 14); glVertex2f(px + pw - kPad, y - 13); glVertex2f(px + kPad, y - 13); glEnd();
        y -= titleH - kTitleSize;
    }

    if (bodyLines) y -= 8;
    start = 0;
    for (int i = 0; i < bodyLines; ++i) {
        size_t e = body.find('\n', start); if (e == std::string::npos) e = body.size();
        y -= 29;
        TextRender::Draw(body.substr(start, e - start), w / 2.0f, y + 4, kBodySize, 0.90f, 0.86f, 0.78f, 1, 1);
        start = e + 1;
    }
    if (bodyLines) y -= 14;

    Layout l; l.x = px + 16; l.w = pw - 32; l.top = y; l.rowH = kRowH; l.count = (int)entries.size();
    for (int i = 0; i < (int)entries.size(); ++i) {
        const Entry& en = entries[i];
        const float r0 = y - kRowH * (i + 1), textY = r0 + (kRowH - kRowSize) / 2 + 3;
        const bool sel = i == selected && en.enabled;
        if (sel) {   // 고른 줄: 옅은 금빛 띠 + 왼쪽 마름모
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glBegin(GL_QUADS);
            glColor4f(0.80f, 0.62f, 0.32f, 0.05f); glVertex2f(l.x, r0 + 3); glVertex2f(l.x + l.w, r0 + 3);
            glColor4f(0.80f, 0.62f, 0.32f, 0.22f); glVertex2f(l.x + l.w, r0 + kRowH - 3); glVertex2f(l.x, r0 + kRowH - 3);
            glEnd();
            const float dx = l.x + 16, dy = r0 + kRowH / 2;
            glColor4f(1.0f, 0.82f, 0.45f, 1);
            glBegin(GL_QUADS); glVertex2f(dx, dy - 6); glVertex2f(dx + 6, dy); glVertex2f(dx, dy + 6); glVertex2f(dx - 6, dy); glEnd();
        }
        const float c = !en.enabled ? 0.40f : sel ? 1.0f : 0.82f;
        if (en.value.empty()) {
            TextRender::Draw(en.label, w / 2.0f, textY, kRowSize, c, c * (sel ? 0.92f : 0.97f), c * (sel ? 0.78f : 0.90f), 1, 1, sel);
        } else {     // 설정 항목: 왼쪽 이름, 오른쪽 ◀ 값 ▶
            TextRender::Draw(en.label, l.x + 38, textY, kRowSize, c, c * 0.95f, c * 0.86f, 1, 0, sel);
            const float vx = l.x + l.w - 95;
            TextRender::Draw(en.value, vx, textY, kRowSize, c, c * 0.92f, c * 0.78f, 1, 1, sel);
            const float a = sel ? 1.0f : 0.45f;
            Arrow(vx - 78, r0 + kRowH / 2, -1, a);
            Arrow(vx + 78, r0 + kRowH / 2, 1, a);
        }
    }
    if (!footer.empty())
        TextRender::Draw(footer, w / 2.0f, py + kPad * 0.6f + 4, kFootSize, 0.70f, 0.66f, 0.58f, 1, 1);
    return l;
}

int HitTest(const Layout& l, float x, float y)
{
    if (x < l.x || x > l.x + l.w || y > l.top) return -1;
    const int i = (int)((l.top - y) / l.rowH);
    return i >= 0 && i < l.count ? i : -1;
}

}
