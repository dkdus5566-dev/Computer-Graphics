// 게임 전체 글자 (설명은 TextRender.h)
#define NOMINMAX
#include <windows.h>
#include <algorithm>
namespace Gdiplus { using std::min; using std::max; }   // GDI+ 헤더가 min/max를 쓴다 (NOMINMAX로 매크로를 껐으므로)
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")   // 프로젝트 설정을 바꾸지 않고 GDI+ 라이브러리를 연결한다

#include "TextRender.h"
#include <GL/freeglut.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <vector>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

namespace {
bool ready = false;
std::unique_ptr<Gdiplus::PrivateFontCollection> fontFiles;   // Fonts/ 폴더에서 읽은 글꼴 (Regular + Bold 한 family)
std::unique_ptr<Gdiplus::FontFamily> family, installed, fallback;
const Gdiplus::FontFamily* mainFamily = nullptr;

// Fonts/의 Regular·Bold 파일을 한 컬렉션에 넣는다 → 같은 family 안에서 굵기(FontStyleBold)로 고를 수 있다
const Gdiplus::FontFamily* LoadFontFiles()
{
    fontFiles.reset(new Gdiplus::PrivateFontCollection());
    for (const wchar_t* path : { L"Fonts/NotoSerifKR-Regular.ttf", L"Fonts/NotoSerifKR-Bold.ttf" }) fontFiles->AddFontFile(path);
    if (fontFiles->GetFamilyCount() < 1) return nullptr;
    family.reset(new Gdiplus::FontFamily());
    int found = 0;
    fontFiles->GetFamilies(1, family.get(), &found);
    return found ? family.get() : nullptr;
}

Gdiplus::FontStyle StyleFor(const Gdiplus::FontFamily* f, bool bold)
{
    if (bold && f->IsStyleAvailable(Gdiplus::FontStyleBold)) return Gdiplus::FontStyleBold;
    if (f->IsStyleAvailable(Gdiplus::FontStyleRegular)) return Gdiplus::FontStyleRegular;
    return f->IsStyleAvailable(Gdiplus::FontStyleBold) ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular;
}
const Gdiplus::FontFamily* FamilyFor(bool) { return mainFamily ? mainFamily : fallback.get(); }

bool NpotSupported()
{
    static int ok = -1;
    if (ok < 0) { const char* v = (const char*)glGetString(GL_VERSION); ok = v && std::atoi(v) >= 2; }
    return ok == 1;
}

// GDI+ 비트맵(메모리 순서 B,G,R,A) → R,G,B,A. 텍스처 좌표 t=0이 아래가 되도록 위아래를 뒤집는다
void BitmapToRgba(Gdiplus::Bitmap& bmp, std::vector<unsigned char>& rgba)
{
    const int w = (int)bmp.GetWidth(), h = (int)bmp.GetHeight();
    Gdiplus::Rect r(0, 0, w, h);
    Gdiplus::BitmapData d;
    rgba.assign((size_t)w * h * 4, 0);
    if (bmp.LockBits(&r, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &d) != Gdiplus::Ok) return;
    for (int y = 0; y < h; ++y) {
        const unsigned char* src = (const unsigned char*)d.Scan0 + (size_t)y * d.Stride;
        unsigned char* dst = &rgba[(size_t)(h - 1 - y) * w * 4];
        for (int x = 0; x < w; ++x) { dst[x * 4] = src[x * 4 + 2]; dst[x * 4 + 1] = src[x * 4 + 1]; dst[x * 4 + 2] = src[x * 4]; dst[x * 4 + 3] = src[x * 4 + 3]; }
    }
    bmp.UnlockBits(&d);
}

struct Cached { TextImage img; float pad; };
std::map<std::string, Cached>& Cache() { static std::map<std::string, Cached> c; return c; }

const Cached& Get(const std::string& utf8, float sizePx, bool bold)
{
    const std::string key = utf8 + (bold ? "|b|" : "|r|") + std::to_string((int)std::lround(sizePx * 10));
    auto it = Cache().find(key);
    if (it != Cache().end()) return it->second;
    Cached c;
    c.img = TextRender::Make(L"", TextRender::Widen(utf8), sizePx, 4000, false, 0xFFFFFFFF, bold);   // 흰 글자 → glColor로 색을 곱한다
    c.pad = sizePx * 0.4f;
    return Cache()[key] = c;
}
}

namespace TextRender {

std::wstring Widen(const std::string& s)
{
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

bool Init()
{
    if (ready) return true;
    static ULONG_PTR token;
    Gdiplus::GdiplusStartupInput in;
    if (Gdiplus::GdiplusStartup(&token, &in, nullptr) != Gdiplus::Ok) { printf("GDI+를 시작하지 못함\n"); return false; }
    // Noto Serif KR (SIL OFL 1.1, Fonts/OFL.txt): ① 저장소 Fonts/ 폴더의 파일 → ② Windows에 설치된 글꼴 → ③ 맑은 고딕
    mainFamily = LoadFontFiles();
    if (!mainFamily) {
        installed.reset(new Gdiplus::FontFamily(L"Noto Serif KR"));
        if (installed->IsAvailable()) mainFamily = installed.get();
        else printf("Noto Serif KR을 찾지 못해 맑은 고딕으로 그립니다 (Fonts/ 폴더 확인)\n");
    }
    fallback.reset(new Gdiplus::FontFamily(L"Malgun Gothic"));
    if (!fallback->IsAvailable()) fallback.reset(Gdiplus::FontFamily::GenericSansSerif()->Clone());
    ready = true;
    return true;
}

unsigned Upload(int w, int h, const unsigned char* rgba, bool repeat)
{
    unsigned id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (NpotSupported()) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    } else {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    }
    return id;
}

// 글자 외곽선(GraphicsPath)에 그림자·검은 테두리를 두르고 채운다 → 어떤 배경 위에서도 읽힌다
// 한 줄이 maxW를 넘으면 띄어쓰기 자리에서만 나누고, 줄 길이가 비슷해지도록 나눈다 (균형 줄바꿈).
// GDI+에 맡기면 한글을 글자 단위로 끊어 "전해 / 진다."처럼 단어가 잘리고 마지막 줄에 한 글자만 남는다.
static std::wstring WrapBalanced(Gdiplus::Graphics& g, const Gdiplus::Font& font, const Gdiplus::StringFormat& fmt, const std::wstring& text, float maxW)
{
    auto width = [&](const std::wstring& s) {
        Gdiplus::RectF box; g.MeasureString(s.c_str(), -1, &font, Gdiplus::RectF(0, 0, 100000, 10000), &fmt, &box);
        return box.Width;
    };
    std::wstring out;
    size_t start = 0;
    while (start <= text.size()) {                       // 원래 있던 줄('\n')마다
        size_t end = text.find(L'\n', start); if (end == std::wstring::npos) end = text.size();
        const std::wstring line = text.substr(start, end - start);
        if (!out.empty()) out += L'\n';
        const float total = width(line);
        if (total <= maxW || line.find(L' ') == std::wstring::npos) { out += line; start = end + 1; continue; }
        std::vector<std::wstring> words; size_t p = 0;
        while (p <= line.size()) { size_t q = line.find(L' ', p); if (q == std::wstring::npos) q = line.size(); words.push_back(line.substr(p, q - p)); p = q + 1; }
        for (int n = (int)std::ceil(total / maxW); n <= (int)words.size(); ++n) {
            const float target = total / n;              // 줄마다 이 길이쯤에서 나눈다
            std::vector<std::wstring> lines(1);
            for (const std::wstring& wd : words) {
                std::wstring cand = lines.back().empty() ? wd : lines.back() + L" " + wd;
                // 목표 길이를 넘을 때: 넣은 쪽과 안 넣은 쪽 중 목표에 더 가까운 쪽으로 (단, maxW는 넘지 않게)
                if (!lines.back().empty() && (int)lines.size() < n) {
                    const float withW = width(cand), withoutW = width(lines.back());
                    if (withW > maxW || (withW > target && withW - target > target - withoutW)) { lines.push_back(wd); continue; }
                }
                lines.back() = cand;
            }
            bool fits = true;
            for (const std::wstring& l : lines) if (width(l) > maxW) { fits = false; break; }
            if (fits || n == (int)words.size()) {
                for (size_t i = 0; i < lines.size(); ++i) { if (i) out += L'\n'; out += lines[i]; }
                break;
            }
        }
        start = end + 1;
    }
    return out;
}

TextImage Make(const std::wstring& speaker, const std::wstring& rawText, float size, int maxW, bool center, unsigned fillArgb, bool bold)
{
    using namespace Gdiplus;
    Init();
    const FontFamily* family = FamilyFor(bold);
    const FontFamily* sfamily = FamilyFor(true);
    const FontStyle style = StyleFor(family, bold), sstyle = StyleFor(sfamily, true);
    Font font(family, size, style, UnitPixel), sfont(sfamily, size * 0.72f, sstyle, UnitPixel);
    StringFormat fmt(StringFormat::GenericTypographic());   // 앞뒤 여백 없이 정확한 폭
    fmt.SetAlignment(center ? StringAlignmentCenter : StringAlignmentNear);
    fmt.SetFormatFlags(fmt.GetFormatFlags() | StringFormatFlagsMeasureTrailingSpaces | StringFormatFlagsNoWrap);   // 줄바꿈은 직접 한다

    Bitmap probe(1, 1, PixelFormat32bppARGB); Graphics pg(&probe);
    pg.SetTextRenderingHint(TextRenderingHintAntiAlias);
    const std::wstring text = WrapBalanced(pg, font, fmt, rawText, (float)maxW);
    RectF layout(0, 0, (REAL)maxW, 10000), box, sbox;
    pg.MeasureString(text.c_str(), -1, &font, layout, &fmt, &box);
    float speakerH = 0;
    if (!speaker.empty()) { pg.MeasureString(speaker.c_str(), -1, &sfont, layout, &fmt, &sbox); speakerH = sbox.Height + size * 0.15f; }
    const int pad = (int)std::ceil(size * 0.4f);
    const int innerW = center ? maxW : (int)std::ceil(std::max(box.Width, sbox.Width)) + 2;   // 왼쪽 정렬이면 글자 폭만큼만
    TextImage img;
    img.w = innerW + pad * 2;
    img.h = (int)std::ceil(speakerH + box.Height) + pad * 2;

    Bitmap bmp(img.w, img.h, PixelFormat32bppARGB);
    Graphics g(&bmp);
    g.Clear(Color(0, 0, 0, 0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    auto drawPath = [&](const std::wstring& s, const FontFamily* f, int st, float em, float top, Color c) {
        GraphicsPath path;
        RectF rect((REAL)pad, top, (REAL)innerW, 10000);
        path.AddString(s.c_str(), -1, f, st, em, rect, &fmt);
        Matrix shift; shift.Translate(em * 0.06f, em * 0.08f);
        GraphicsPath shadow; shadow.AddPath(&path, FALSE); shadow.Transform(&shift);
        SolidBrush sb(Color(150, 0, 0, 0)); g.FillPath(&sb, &shadow);         // 그림자
        Pen outline(Color(230, 10, 8, 6), em * 0.14f); outline.SetLineJoin(LineJoinRound);
        g.DrawPath(&outline, &path);                                         // 테두리
        SolidBrush fb(c); g.FillPath(&fb, &path);                            // 글자
    };
    if (!speaker.empty()) drawPath(speaker, sfamily, sstyle, size * 0.72f, (REAL)pad, Color(255, 222, 176, 92));
    drawPath(text, family, style, size, pad + speakerH, Color(fillArgb));
    std::vector<unsigned char> rgba;
    BitmapToRgba(bmp, rgba);
    img.id = Upload(img.w, img.h, rgba.data(), false);
    return img;
}

float Width(const std::string& utf8, float sizePx, bool bold)
{
    const Cached& c = Get(utf8, sizePx, bold);
    return c.img.w - 2 * c.pad;
}

void Draw(const std::string& utf8, float x, float y, float sizePx, float r, float g, float b, float a, int align, bool bold)
{
    if (utf8.empty() || a <= 0) return;
    const Cached& c = Get(utf8, sizePx, bold);
    const float w = (float)c.img.w, h = (float)c.img.h, textW = w - 2 * c.pad;
    float left = x - c.pad;
    if (align == 1) left = x - textW / 2 - c.pad;
    else if (align == 2) left = x - textW - c.pad;
    const float bottom = y - c.pad;
    const GLboolean blend = glIsEnabled(GL_BLEND);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glBindTexture(GL_TEXTURE_2D, c.img.id);
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(left, bottom);     glTexCoord2f(1, 0); glVertex2f(left + w, bottom);
    glTexCoord2f(1, 1); glVertex2f(left + w, bottom + h); glTexCoord2f(0, 1); glVertex2f(left, bottom + h);
    glEnd();
    glDisable(GL_TEXTURE_2D);
    if (!blend) glDisable(GL_BLEND);
}

}
