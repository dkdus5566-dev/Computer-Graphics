// 벽화 컨셉 시네마틱 (설명은 Cinematic.h)
#define NOMINMAX
#include <windows.h>
#include <algorithm>
namespace Gdiplus { using std::min; using std::max; }   // GDI+ 헤더가 min/max를 쓴다 (NOMINMAX로 매크로를 껐으므로)
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")   // 프로젝트 설정을 바꾸지 않고 GDI+ 라이브러리를 연결한다

#include "Cinematic.h"
#include "TextRender.h"
#include <GL/freeglut.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

namespace {
const float kRefWidth   = 1600.0f;   // 글자 텍스처는 화면 폭 1600 기준 픽셀로 만들고, 실제 화면 폭에 맞춰 늘이거나 줄인다
const float kFadeText   = 0.6f;      // 자막 페이드 인·아웃 (초)
const float kCrossfade  = 2.0f;      // 장면 전환 (초): 앞 절반은 이전 그림이 검게 사라지고, 뒤 절반은 다음 그림이 나타난다
const float kFadeEnd    = 1.5f;      // 마지막에 검은 화면으로 (초)
const float kImageHold  = 4.5f;      // 자막 없는 장면을 보여 주는 시간 (초, 전환 2초 포함): 그림이 다 나온 뒤 약 2.5초 머문다
// plain(유물 복원 장면): 확대·이동 없이 같은 구도로 고정하고, 검은 화면 없이 바로 겹쳐 바꿔 유물 위치가 흔들리지 않게 한다
const float kCrossfadePlain = 0.9f;  // 그림끼리 바로 겹쳐 바꾸는 시간 (pace 적용 전)
const float kImageHoldPlain = 2.8f;  // 그림 한 장 보여 주는 시간 (전환 포함, pace 적용 전) — pace 2.2면 약 1.3초

// ───────────── 문자열·GDI+ 준비 ─────────────
std::wstring Trim(const std::wstring& s)
{
    size_t a = s.find_first_not_of(L" \t\r\n﻿"), b = s.find_last_not_of(L" \t\r\n");
    return a == std::wstring::npos ? std::wstring() : s.substr(a, b - a + 1);
}

// GDI+ 비트맵(메모리 순서 B,G,R,A) → OpenGL용 R,G,B,A 배열. 텍스처 좌표 t=0이 아래가 되도록 위아래를 뒤집는다
bool BitmapToRgba(Gdiplus::Bitmap& bmp, int& w, int& h, std::vector<unsigned char>& rgba)
{
    w = (int)bmp.GetWidth(); h = (int)bmp.GetHeight();
    Gdiplus::Rect r(0, 0, w, h);
    Gdiplus::BitmapData d;
    if (bmp.LockBits(&r, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &d) != Gdiplus::Ok) return false;
    rgba.resize((size_t)w * h * 4);
    for (int y = 0; y < h; ++y) {
        const unsigned char* src = (const unsigned char*)d.Scan0 + (size_t)y * d.Stride;
        unsigned char* dst = &rgba[(size_t)(h - 1 - y) * w * 4];
        for (int x = 0; x < w; ++x) { dst[x * 4] = src[x * 4 + 2]; dst[x * 4 + 1] = src[x * 4 + 1]; dst[x * 4 + 2] = src[x * 4]; dst[x * 4 + 3] = src[x * 4 + 3]; }
    }
    bmp.UnlockBits(&d);
    return true;
}

unsigned LoadImageTexture(const std::wstring& path)
{
    Gdiplus::Bitmap bmp(path.c_str());
    int w, h; std::vector<unsigned char> rgba;
    if (bmp.GetLastStatus() != Gdiplus::Ok || !BitmapToRgba(bmp, w, h, rgba)) { wprintf(L"그림을 열 수 없음: %ls\n", path.c_str()); return 0; }
    return TextRender::Upload(w, h, rgba.data(), false);
}

// ───────────── 벽화 효과용 텍스처 (코드로 그림) ─────────────
unsigned rng = 777;
float Rand() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) / 16777216.0f; }

// 회반죽: 밝은 바탕에 얼룩·작은 구멍·금. 그림 위에 "곱하기" 혼합으로 덮으면 오래된 벽화처럼 보인다
unsigned MakePlaster()
{
    const int N = 512;
    std::vector<float> v(N * N);
    for (int i = 0; i < N * N; ++i) v[i] = 0.93f + 0.07f * Rand();
    for (int k = 0; k < 90; ++k) {                       // 얼룩 (흐릿한 원)
        float cx = Rand() * N, cy = Rand() * N, r = 10 + Rand() * 60, d = 0.05f + 0.08f * Rand();
        for (int y = (int)(cy - r); y <= (int)(cy + r); ++y) for (int x = (int)(cx - r); x <= (int)(cx + r); ++x) {
            float q = ((x - cx) * (x - cx) + (y - cy) * (y - cy)) / (r * r); if (q > 1) continue;
            v[((y % N + N) % N) * N + (x % N + N) % N] -= d * (1 - q);
        }
    }
    for (int k = 0; k < 40; ++k) {                       // 금 (비틀비틀 이어지는 선)
        float x = Rand() * N, y = Rand() * N, a = Rand() * 6.283f; int len = 40 + (int)(Rand() * 160);
        for (int i = 0; i < len; ++i) {
            v[(((int)y % N + N) % N) * N + ((int)x % N + N) % N] *= 0.7f;
            a += (Rand() - 0.5f) * 0.8f; x += std::cos(a); y += std::sin(a);
        }
    }
    std::vector<unsigned char> rgba((size_t)N * N * 4);
    for (int i = 0; i < N * N; ++i) {
        float c = std::clamp(v[i], 0.0f, 1.0f);
        rgba[i * 4] = (unsigned char)(255 * c); rgba[i * 4 + 1] = (unsigned char)(240 * c); rgba[i * 4 + 2] = (unsigned char)(214 * c); rgba[i * 4 + 3] = 255;   // 살짝 누런빛
    }
    return TextRender::Upload(N, N, rgba.data(), true);
}

// 그리스 문양(메안더) 띠: 벽화 위아래 테두리
unsigned MakeBand()
{
    static const char* key[8] = { "1111111.", "1.....1.", "1.111.1.", "1.1.1.1.", "1.1...1.", "1.11111.", "1.......", "11111111" };
    const int W = 256, H = 64, s = 6, top = 8;          // 위아래 8px는 테두리 선
    std::vector<unsigned char> rgba((size_t)W * H * 4);
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        float n = 0.85f + 0.15f * Rand();
        bool edge = y < 4 || y >= H - 4, line = false;
        if (y >= top && y < top + 8 * s) line = key[7 - ((y - top) / s) % 8][(x / s) % 8] == '1';
        unsigned char* p = &rgba[((size_t)y * W + x) * 4];
        if (edge || line) { p[0] = (unsigned char)(150 * n); p[1] = (unsigned char)(52 * n); p[2] = (unsigned char)(30 * n); }
        else              { p[0] = (unsigned char)(196 * n); p[1] = (unsigned char)(150 * n); p[2] = (unsigned char)(88 * n); }
        p[3] = 255;
    }
    return TextRender::Upload(W, H, rgba.data(), true);
}

void Quad(float x0, float y0, float x1, float y1, float s0, float t0, float s1, float t1)
{
    glBegin(GL_QUADS);
    glTexCoord2f(s0, t0); glVertex2f(x0, y0); glTexCoord2f(s1, t0); glVertex2f(x1, y0);
    glTexCoord2f(s1, t1); glVertex2f(x1, y1); glTexCoord2f(s0, t1); glVertex2f(x0, y1);
    glEnd();
}

// 세로 그라데이션 사각형 (아래쪽 색 → 위쪽 색). 자막 뒤 어둡게, 가장자리 어둡게(비네트)에 쓴다
void Gradient(float x0, float y0, float x1, float y1, float a0, float a1, bool vertical)
{
    glBegin(GL_QUADS);
    if (vertical) {
        glColor4f(0, 0, 0, a0); glVertex2f(x0, y0); glVertex2f(x1, y0);
        glColor4f(0, 0, 0, a1); glVertex2f(x1, y1); glVertex2f(x0, y1);
    } else {
        glColor4f(0, 0, 0, a0); glVertex2f(x0, y0); glColor4f(0, 0, 0, a1); glVertex2f(x1, y0);
        glColor4f(0, 0, 0, a1); glVertex2f(x1, y1); glColor4f(0, 0, 0, a0); glVertex2f(x0, y1);
    }
    glEnd();
}

float Smooth01(float x) { x = std::clamp(x, 0.0f, 1.0f); return x * x * (3 - 2 * x); }
}

// ───────────── 대본 읽기 ─────────────
bool Cinematic::Load(const char* scriptPath, float paceScale, bool plainLook)
{
    pace = paceScale; plain = plainLook;
    TextRender::Init();   // GDI+ 시작, Noto Serif KR 불러오기
    std::ifstream in(scriptPath, std::ios::binary);
    if (!in) { printf("대본 파일을 열 수 없음: %s\n", scriptPath); return false; }
    std::stringstream ss; ss << in.rdbuf();
    std::wistringstream lines(TextRender::Widen(ss.str()));

    scenes.clear();
    std::wstring line, speaker, buffer;
    auto flush = [&]() {
        buffer = Trim(buffer);
        if (!buffer.empty() && !scenes.empty()) { Block b; b.speaker = speaker; b.text = buffer; scenes.back().blocks.push_back(b); }
        buffer.clear();
    };
    while (std::getline(lines, line)) {
        std::wstring t = Trim(line);
        if (!t.empty() && t[0] == L';') continue;
        if (t.empty()) { flush(); continue; }
        if (t.rfind(L"==", 0) == 0) {                        // == 이미지 | 장면 제목
            flush();
            Scene s; std::wstring rest = t.substr(2); size_t bar = rest.find(L'|');
            std::wstring path = Trim(rest.substr(0, bar));
            if (bar != std::wstring::npos) s.title = Trim(rest.substr(bar + 1));
            s.image = LoadImageTexture(path);
            scenes.push_back(s); speaker.clear();
        } else if (t[0] == L'>') { flush(); speaker = Trim(t.substr(1)); }
        else if (t.rfind(L"!!", 0) == 0) {                   // 가운데 큰 자막
            flush();
            if (!scenes.empty()) { Block b; b.big = true; b.text = Trim(t.substr(2)); scenes.back().blocks.push_back(b); }
        } else { if (!buffer.empty()) buffer += L'\n'; buffer += t; }
    }
    flush();

    // 글자 그림 만들기. 표시 시간 = 기본 3.2초 + 글자당 0.065초 (긴 자막일수록 오래)
    for (Scene& s : scenes) {
        if (!s.title.empty()) s.titleTex = TextRender::Make(L"", s.title, 32, 1100, false, 0xFFECCE8C, true);
        for (Block& b : s.blocks) {
            if (b.big) b.tex = TextRender::Make(L"", b.text, 48, 1520, true, 0xFFF6E2AA, true);
            else b.tex = TextRender::Make(b.speaker, b.text, 32, 1500, true, b.speaker == L"미노타우르스" ? 0xFFFFD6BE : 0xFFFAF6EC);
            b.duration = (b.big ? 4.0f : 3.2f) + 0.065f * (float)b.text.size();
        }
    }
    {
        hint = TextRender::Make(L"", plain ? L"Space  길게 눌러  건너뛰기" : L"Space  다음      Space  길게 눌러  건너뛰기", 20, 520, false, 0xC8E6DCC8);
    }
    plaster = MakePlaster();
    band = MakeBand();
    size_t blocks = 0; for (auto& s : scenes) blocks += s.blocks.size();
    printf("시네마틱 %s: 장면 %d개, 자막 %d개\n", scriptPath, (int)scenes.size(), (int)blocks);
    return !scenes.empty();
}

void Cinematic::Start()
{
    running = !scenes.empty(); skipping = false; finishing = false;
    scene = 0; block = 0; blockTime = -1.4f; sceneTime = 0; total = 0;
    prevScene = -1; crossfade = 0; fadeOut = 0;          // 첫 장면은 검은 화면에서 서서히
}

void Cinematic::Next()
{
    if (!running || skipping || scene >= (int)scenes.size()) return;
    const auto& bl = scenes[scene].blocks;
    if (bl.empty() && !finishing) { if (crossfade >= 1) NextScene(); return; }   // 자막 없는 장면: 다음 그림으로 (전환 중에는 무시)
    if (block >= (int)bl.size()) return;
    if (blockTime < 0) blockTime = 0;                                   // 자막이 나오기 전이면 바로 나오게
    else if (blockTime < bl[block].duration - kFadeText) blockTime = bl[block].duration - kFadeText;   // 지금 자막을 페이드 아웃
}

void Cinematic::Skip() { if (running) skipping = true; }

void Cinematic::Advance()
{
    ++block; blockTime = 0;
    if (block < (int)scenes[scene].blocks.size()) return;
    NextScene();
}

void Cinematic::NextScene()
{
    if (scene + 1 < (int)scenes.size()) {                // 다음 장면: 검은 화면을 거쳐 바꾼다
        prevScene = scene; prevSceneTime = sceneTime; ++scene; block = 0; crossfade = 0; sceneTime = 0;
        blockTime = -1.6f;                                // 다음 그림이 다 나온 뒤에 자막
    } else {
        block = (int)scenes[scene].blocks.size();         // 끝: 검은 화면으로
        finishing = true;
    }
}

void Cinematic::Update(float dt)
{
    if (!running) return;
    dt *= pace;                                          // 빠르게 재생하면 모든 연출 시간이 함께 줄어든다
    total += dt; sceneTime += dt;
    crossfade = std::min(1.0f, crossfade + dt / (plain ? kCrossfadePlain : kCrossfade));
    const auto& bl = scenes[scene].blocks;
    if (!skipping && !finishing && bl.empty() && sceneTime >= (plain ? kImageHoldPlain : kImageHold)) NextScene();   // 자막 없는 장면은 그림만 보여 주고 넘어간다
    if (skipping || finishing) {
        fadeOut += dt / (skipping ? 0.8f : kFadeEnd);
        if (fadeOut >= 1) running = false;
        return;
    }
    if (block >= (int)scenes[scene].blocks.size()) return;   // 자막 없는 장면
    blockTime += dt;
    if (blockTime >= scenes[scene].blocks[block].duration) Advance();
}

// 장면 그림: 화면을 가득 채우도록 잘라 붙이고(cover), 시간에 따라 천천히 확대·이동한다 (켄 번스 효과)
void Cinematic::DrawImage(int s, float alpha, float t, int w, int h)
{
    if (s < 0 || !scenes[s].image || alpha <= 0) return;
    const float imgAspect = 16.0f / 9.0f, scrAspect = (float)w / h;
    float sw = 1, sh = 1;                                // 보일 텍스처 범위 (0~1)
    if (scrAspect > imgAspect) sh = imgAspect / scrAspect; else sw = scrAspect / imgAspect;
    float cx = 0.5f, cy = 0.5f;                          // plain: 확대·이동 없이 가운데 고정 (장면마다 구도가 같다)
    if (!plain) {
        const float zoom = 1.04f + std::min(t, 40.0f) * 0.0035f;
        sw /= zoom; sh /= zoom;
        static const float dir[4][2] = { { 1, 0.3f }, { -1, 0.2f }, { 0.4f, -1 }, { -0.6f, -0.6f } };
        const float p = std::min(t / 25.0f, 1.0f) * 2 - 1;   // -1 → 1 로 천천히 이동
        cx = 0.5f + dir[s % 4][0] * (1 - sw) * 0.5f * p; cy = 0.5f + dir[s % 4][1] * (1 - sh) * 0.5f * p;
    }
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, scenes[s].image);
    glColor4f(1, 1, 1, alpha);
    Quad(0, 0, (float)w, (float)h, cx - sw / 2, cy - sh / 2, cx + sw / 2, cy + sh / 2);
    glDisable(GL_TEXTURE_2D);
}

void Cinematic::DrawLabel(const TextTex& t, float cx, float y, float scale, float alpha, bool center)
{
    if (!t.id || alpha <= 0) return;
    const float w = t.w * scale, h = t.h * scale, x = center ? cx - w / 2 : cx;
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, t.id);
    glColor4f(1, 1, 1, alpha);
    Quad(x, y, x + w, y + h, 0, 0, 1, 1);
    glDisable(GL_TEXTURE_2D);
}

void Cinematic::Draw(int w, int h)
{
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (scenes.empty()) return;
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); gluOrtho2D(0, w, 0, h);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_LIGHTING); glDisable(GL_DEPTH_TEST); glDisable(GL_FOG);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    const float W = (float)w, H = (float)h, k = W / kRefWidth;

    // 1) 그림: 이전 장면 위에 새 장면을 점점 진하게 (첫 장면은 검은 화면에서)
    // 장면 전환은 겹치지 않고 검은 화면을 거친다: 이전 그림 페이드 아웃 → 다음 그림 페이드 인
    // plain(유물 복원 장면)은 검은 화면 없이 이전 그림 위에 다음 그림을 바로 겹친다 (같은 구도라 유물이 제자리에 있다)
    const bool first = prevScene < 0;
    const float outA = first ? 0 : plain ? (crossfade < 1 ? 1.0f : 0.0f) : 1 - Smooth01(crossfade * 2);
    const float cf = first || plain ? Smooth01(crossfade) : Smooth01(crossfade * 2 - 1);   // 다음 그림의 진하기
    if (outA > 0) DrawImage(prevScene, outA, prevSceneTime + sceneTime, w, h);   // 이전 그림은 하던 확대·이동을 이어 가며 어두워진다
    DrawImage(scene, cf, sceneTime, w, h);

    // 2) 벽화 효과: 회반죽을 곱하기 혼합으로 덮고(밝은 곳은 그대로, 금·얼룩은 어둡게), 위아래 문양 띠, 가장자리 어둡게
    //    plain(유물 복원 장면)이면 회반죽과 글자 뒤 어둡게는 빼고 문양 띠·가장자리만
    glEnable(GL_TEXTURE_2D);
    if (!plain) {
        glBlendFunc(GL_DST_COLOR, GL_ZERO);
        glBindTexture(GL_TEXTURE_2D, plaster);
        glColor4f(1, 1, 1, 1);
        Quad(0, 0, W, H, 0, 0, W / 700.0f, H / 700.0f);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    const float bandH = H * 0.045f;
    glBindTexture(GL_TEXTURE_2D, band);
    glColor4f(1, 1, 1, 1);
    const float rep = W / (bandH * 4);
    Quad(0, H - bandH, W, H, 0, 0, rep, 1);
    Quad(0, 0, W, bandH, 0, 0, rep, 1);
    glDisable(GL_TEXTURE_2D);
    if (!plain) {
        Gradient(0, bandH, W, H * 0.40f, 0.78f, 0, true);                  // 자막 뒤 어둡게
        Gradient(0, H - bandH - H * 0.16f, W, H - bandH, 0, 0.45f, true);  // 위쪽 어둡게 (장면 제목)
    }
    Gradient(0, 0, W * 0.12f, H, 0.55f, 0, false);                     // 왼쪽 가장자리
    Gradient(W, 0, W * 0.88f, H, 0.55f, 0, false);                     // 오른쪽 가장자리

    // 3) 글자 (plain이면 없음)
    const Scene& sc = scenes[scene];
    if (!plain) {
    const float titleA = Smooth01((sceneTime - 0.5f) / 1.0f) * (1 - Smooth01((sceneTime - 6.0f) / 1.5f));
    DrawLabel(sc.titleTex, W * 0.05f, H - bandH - sc.titleTex.h * k - H * 0.02f, k, titleA * cf, false);
    if (block < (int)sc.blocks.size() && blockTime > 0) {
        const Block& b = sc.blocks[block];
        const float a = Smooth01(blockTime / kFadeText) * (1 - Smooth01((blockTime - (b.duration - kFadeText)) / kFadeText));
        if (b.big) {
            glColor4f(0, 0, 0, 0.45f * a);                               // 큰 자막: 화면 전체를 살짝 어둡게
            glBegin(GL_QUADS); glVertex2f(0, 0); glVertex2f(W, 0); glVertex2f(W, H); glVertex2f(0, H); glEnd();
            DrawLabel(b.tex, W / 2, H / 2 - b.tex.h * k / 2, k, a, true);
        } else {
            DrawLabel(b.tex, W / 2, bandH + H * 0.04f, k, a, true);
        }
    }
    }
    {   // 조작 안내 (오른쪽 정렬, 오프닝·복원 장면 같은 자리) + 바로 오른쪽에 건너뛰기 원
        // 원 자리는 늘 비워 둬서 원이 나타나도 글자가 움직이지 않는다
        const float hs = k * 0.9f, hw = hint.w * hs, hh = hint.h * hs;
        const float r1 = hh * 0.42f, r0 = r1 * 0.66f, gap = hh * 0.3f, right = W - W * 0.02f;
        const float hx = right - 2 * r1 - gap - hw, hy = bandH + H * 0.008f;
        DrawLabel(hint, hx, hy, hs, 0.75f * (1 - fadeOut), false);
        if (skipAlpha > 0) {
            const float pi = 3.14159265f, cx = right - r1, cy = hy + hh * 0.5f, a = skipAlpha;
            glColor4f(0, 0, 0, 0.45f * a);                   // 바탕
            glBegin(GL_TRIANGLE_FAN); glVertex2f(cx, cy);
            for (int i = 0; i <= 32; ++i) { const float t = i * 2 * pi / 32; glVertex2f(cx + (r1 + 1.5f * k) * std::cos(t), cy + (r1 + 1.5f * k) * std::sin(t)); }
            glEnd();
            auto Arc = [&](float from, float span, int seg) {   // from에서 시계 방향으로 span만큼 고리
                glBegin(GL_TRIANGLE_STRIP);
                for (int i = 0; i <= seg; ++i) {
                    const float t = from - span * i / seg;
                    glVertex2f(cx + r0 * std::cos(t), cy + r0 * std::sin(t));
                    glVertex2f(cx + r1 * std::cos(t), cy + r1 * std::sin(t));
                }
                glEnd();
            };
            glColor4f(1, 1, 1, 0.2f * a); Arc(pi / 2, 2 * pi, 32);                       // 빈 고리
            glColor4f(0.96f, 0.82f, 0.48f, 0.95f * a);                                    // 찬 만큼 금색 (12시에서 시계 방향)
            Arc(pi / 2, std::min(1.0f, skipFill) * 2 * pi, std::max(2, (int)(48 * skipFill)));
        }
    }

    // 4) 처음·끝 검은 화면
    if (fadeOut > 0) {
        glColor4f(0, 0, 0, Smooth01(fadeOut));
        glBegin(GL_QUADS); glVertex2f(0, 0); glVertex2f(W, 0); glVertex2f(W, H); glVertex2f(0, H); glEnd();
    }
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST); glEnable(GL_LIGHTING);
}
