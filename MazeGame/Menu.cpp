// 메뉴 화면 그리기 (설명은 Menu.h)
#include "Menu.h"
#include "Hud.h"
#include "TextRender.h"
#include <GL/freeglut.h>
#include <algorithm>

namespace {
int LineCount(const std::string& s) { return s.empty() ? 0 : 1 + (int)std::count(s.begin(), s.end(), '\n'); }

// 설정 값 양옆의 작은 삼각형 (글꼴에 없는 기호 대신 직접 그린다). k = 배율
void Arrow(float cx, float cy, float dir, float a, float k)
{
    glColor4f(0.95f, 0.78f, 0.42f, a);
    glBegin(GL_TRIANGLES);
    glVertex2f(cx + 6 * k * dir, cy); glVertex2f(cx - 5 * k * dir, cy + 7 * k); glVertex2f(cx - 5 * k * dir, cy - 7 * k);
    glEnd();
}
}

namespace Menu {

float Scale(int h) { return std::max(0.75f, h / 720.0f); }

void Dim(int w, int h, float alpha)
{
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0, 0, 0, alpha);
    glBegin(GL_QUADS); glVertex2f(0, 0); glVertex2f((float)w, 0); glVertex2f((float)w, (float)h); glVertex2f(0, (float)h); glEnd();
}

Layout Draw(int w, int h, const std::string& title, const std::string& body,
            const std::vector<Entry>& entries, int selected, const std::string& footer,
            float cy, const Style& st)
{
    // 모든 크기에 배율 k를 곱한다 (720 기준 값 × 창 높이 / 720)
    const float k = Scale(h);
    const float titleS = st.title * k, bodyS = st.body * k, rowS = st.row * k, rowH = st.rowH * k, footS = st.foot * k;
    const float pad = 34 * k, bodyLineH = bodyS * 1.5f;
    const float valueHalf = 125 * k;          // 설정 항목 오른쪽 "◀ 값 ▶" 자리의 절반 폭

    // 폭: 가장 긴 글자에 맞추되 minW ~ 화면−60
    float contentW = TextRender::Width(title, titleS, true);
    size_t start = 0;
    while (start <= body.size() && !body.empty()) {
        size_t e = body.find('\n', start); if (e == std::string::npos) e = body.size();
        contentW = std::max(contentW, TextRender::Width(body.substr(start, e - start), bodyS));
        start = e + 1;
    }
    for (const Entry& en : entries)
        contentW = std::max(contentW, TextRender::Width(en.label, rowS) + (en.value.empty() ? 0 : valueHalf * 2));   // 설정 항목: 이름 + ◀ 값 ▶ 자리
    const float pw = std::min(std::max(contentW + pad * 2, st.minW * k), w - 60.0f);

    const int bodyLines = LineCount(body);
    const float titleH = title.empty() ? 0.0f : titleS + 24 * k;
    const float bodyH = bodyLines ? bodyLines * bodyLineH + 22 * k : 0, footH = footer.empty() ? 0 : footS + 25 * k;
    const float ph = pad + titleH + bodyH + entries.size() * rowH + footH + pad * 0.6f;
    if (cy < 0) cy = h / 2.0f;
    const float px = (w - pw) / 2, py = cy - ph / 2;
    Hud::Panel(px, py, pw, ph, 0.9f);

    float y = py + ph - pad;
    if (!title.empty()) {
        y -= titleS;
        TextRender::Draw(title, w / 2.0f, y, titleS, 0.97f, 0.80f, 0.44f, 1, 1, true);
        // 제목 아래 가는 청동 선
        glColor4f(0.80f, 0.62f, 0.32f, 0.6f);
        const float ly = y - 14 * k;
        glBegin(GL_QUADS); glVertex2f(px + pad, ly); glVertex2f(px + pw - pad, ly); glVertex2f(px + pw - pad, ly + 1); glVertex2f(px + pad, ly + 1); glEnd();
        y -= titleH - titleS;
    }

    if (bodyLines) y -= 8 * k;
    start = 0;
    for (int i = 0; i < bodyLines; ++i) {
        size_t e = body.find('\n', start); if (e == std::string::npos) e = body.size();
        y -= bodyLineH;
        TextRender::Draw(body.substr(start, e - start), w / 2.0f, y + 4 * k, bodyS, 0.90f, 0.86f, 0.78f, 1, 1);
        start = e + 1;
    }
    if (bodyLines) y -= 14 * k;

    Layout l; l.x = px + 16 * k; l.w = pw - 32 * k; l.top = y; l.rowH = rowH; l.count = (int)entries.size();
    l.valueX = l.x + l.w - valueHalf + 30 * k; l.arrowDx = 78 * k;
    for (int i = 0; i < (int)entries.size(); ++i) {
        const Entry& en = entries[i];
        const float r0 = y - rowH * (i + 1), textY = r0 + (rowH - rowS) / 2 + 3 * k;
        const bool sel = i == selected && en.enabled;
        if (sel) {   // 고른 줄: 옅은 금빛 띠 + 왼쪽 마름모
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glBegin(GL_QUADS);
            glColor4f(0.80f, 0.62f, 0.32f, 0.05f); glVertex2f(l.x, r0 + 3 * k); glVertex2f(l.x + l.w, r0 + 3 * k);
            glColor4f(0.80f, 0.62f, 0.32f, 0.22f); glVertex2f(l.x + l.w, r0 + rowH - 3 * k); glVertex2f(l.x, r0 + rowH - 3 * k);
            glEnd();
            const float dx = l.x + 16 * k, dy = r0 + rowH / 2, d = 6 * k;
            glColor4f(1.0f, 0.82f, 0.45f, 1);
            glBegin(GL_QUADS); glVertex2f(dx, dy - d); glVertex2f(dx + d, dy); glVertex2f(dx, dy + d); glVertex2f(dx - d, dy); glEnd();
        }
        const float c = !en.enabled ? 0.40f : sel ? 1.0f : 0.82f;
        if (en.value.empty()) {
            TextRender::Draw(en.label, w / 2.0f, textY, rowS, c, c * (sel ? 0.92f : 0.97f), c * (sel ? 0.78f : 0.90f), 1, 1, sel);
        } else {     // 설정 항목: 왼쪽 이름, 오른쪽 ◀ 값 ▶
            TextRender::Draw(en.label, l.x + 38 * k, textY, rowS, c, c * 0.95f, c * 0.86f, 1, 0, sel);
            TextRender::Draw(en.value, l.valueX, textY, rowS, c, c * 0.92f, c * 0.78f, 1, 1, sel);
            const float a = sel ? 1.0f : 0.45f;
            Arrow(l.valueX - l.arrowDx, r0 + rowH / 2, -1, a, k);
            Arrow(l.valueX + l.arrowDx, r0 + rowH / 2, 1, a, k);
        }
    }
    if (!footer.empty())
        TextRender::Draw(footer, w / 2.0f, py + pad * 0.6f + 4 * k, footS, 0.70f, 0.66f, 0.58f, 1, 1);
    return l;
}

int HitTest(const Layout& l, float x, float y)
{
    if (x < l.x || x > l.x + l.w || y > l.top) return -1;
    const int i = (int)((l.top - y) / l.rowH);
    return i >= 0 && i < l.count ? i : -1;
}

}
