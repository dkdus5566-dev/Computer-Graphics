#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>
#include <algorithm>
#include <map>
#include <string>
#include "HudText.h"

namespace {
std::wstring Decode(const std::string& utf8)
{
    if (utf8.empty()) return {};
    const int bytes = static_cast<int>(utf8.size());
    const int length = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), bytes, nullptr, 0);
    std::wstring result(length, L'\0');
    if (length) MultiByteToWideChar(CP_UTF8, 0, utf8.data(), bytes, result.data(), length);
    return result;
}

struct Glyph {
    GLuint list = 0;
    int advance = 0;
};

// 한글과 영문 키 이름을 같은 글꼴로 그린다. 실제로 쓰는 글자만 OpenGL에 올린다.
class Font {
public:
    Font(int pixels, int weight) {
        dc = CreateCompatibleDC(nullptr);
        handle = CreateFontW(-pixels, 0, 0, 0, weight, FALSE, FALSE, FALSE, HANGUL_CHARSET,
            OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, L"Malgun Gothic");
        old = SelectObject(dc, handle);
    }
    ~Font() {
        if (wglGetCurrentContext())
            for (const auto& entry : glyphs) glDeleteLists(entry.second.list, 1);
        SelectObject(dc, old);
        DeleteObject(handle);
        DeleteDC(dc);
    }
    const Glyph& Get(wchar_t ch) {
        auto [it, added] = glyphs.try_emplace(ch);
        if (added) {
            SIZE size{};
            GetTextExtentPoint32W(dc, &ch, 1, &size);
            it->second.advance = size.cx;
            it->second.list = glGenLists(1);
            if (it->second.list && !wglUseFontBitmapsW(dc, ch, 1, it->second.list)) {
                // 드문 미지원 문자도 뒤 글자의 위치에는 영향을 주지 않는다.
                glNewList(it->second.list, GL_COMPILE);
                glBitmap(0, 0, 0, 0, static_cast<float>(size.cx), 0, nullptr);
                glEndList();
            }
        }
        return it->second;
    }
private:
    HDC dc;
    HFONT handle;
    HGDIOBJ old;
    std::map<wchar_t, Glyph> glyphs;
};

Font& GetFont(HudText::Size size)
{
    static Font smallFont(16, FW_NORMAL), body(20, FW_NORMAL), title(30, FW_BOLD);
    if (size == HudText::Size::Small) return smallFont;
    if (size == HudText::Size::Title) return title;
    return body;
}

void DrawLine(float x, float y, const std::wstring& line, Font& font)
{
    auto draw = [&](float px, float py) {
        glRasterPos2f(px, py);
        for (wchar_t ch : line) {
            const Glyph& glyph = font.Get(ch);
            if (glyph.list) glCallList(glyph.list);
        }
    };
    glPushAttrib(GL_CURRENT_BIT);
    glColor3f(.08f, .06f, .04f);
    draw(x + 1, y - 1);
    glPopAttrib();
    draw(x, y);
}
}

void HudText::Draw(float x, float y, const std::string& text, Size size)
{
    DrawLine(x, y, Decode(text), GetFont(size));
}

void HudText::Center(int width, float y, const std::string& text, Size size)
{
    const std::wstring words = Decode(text);
    auto& font = GetFont(size);
    const int limit = std::max(1, static_cast<int>(width) - 24);
    size_t start = 0;
    while (start < words.size()) {
        size_t end = start, space = std::wstring::npos;
        int pixels = 0, beforeSpace = 0;
        while (end < words.size() && words[end] != L'\n') {
            int advance = font.Get(words[end]).advance;
            if (pixels + advance > limit && end > start) break;
            if (words[end] == L' ') { space = end; beforeSpace = pixels; }
            pixels += advance;
            ++end;
        }
        if (end < words.size() && words[end] != L'\n' && words[end] != L' ' && space != std::wstring::npos) {
            end = space;
            pixels = beforeSpace;
        }
        DrawLine(std::max(0.f, (width - pixels) * .5f), y, words.substr(start, end - start), font);
        y -= size == Size::Title ? 38.f : 26.f;
        start = end;
        while (start < words.size() && words[start] == L' ') ++start;
        if (start < words.size() && words[start] == L'\n') ++start;
    }
}
