// 아리아드네의 실타래 능력: 탈출
// 전달하면 출구가 열리는 것은 미로 기반(Game.cpp)에 있다. 여기서는 T 키로 출구까지 빛나는 실을 보여 준다.
//   - 경로: BFS로 찾은 칸 중심점들을 Catmull-Rom 스플라인으로 이어 모퉁이를 둥글게
//   - 실: 바닥 위에 낮게 떠 출렁이는 중심선을 연보라·금색 두 가닥이 나선으로 감고, 바깥에 옅은 보라 발광
//   - 움직임: 출구 쪽으로 흐르는 밝은 마디, 떠오르는 금빛 반짝이, 켤 때 발밑에서 출구 쪽으로 풀려 나가는 연출
// 기본 버전 (미로 기반 담당이 동작 확인용으로 작성). 실타래 담당이 자유롭게 고치고 늘린다.
#include <GL/freeglut.h>
#include <algorithm>
#include <cmath>
#include <queue>
#include <vector>
#include "Ability.h"
#include "Game.h"
#include "Hud.h"
#include "Maze.h"
#include "Player.h"
#include "Sound.h"

namespace {
const float kUnrollTime = 1.2f;     // 켤 때 출구까지 풀려 나가는 시간 (초)
const int   kSamples = 32;          // 칸 사이 한 구간(2.0)을 나누는 점 수. 꼬임이 각지지 않게 촘촘히 (간격 약 0.06)
const float kHover = 0.20f;         // 실 중심선 높이
const float kTwistRadius = 0.04f;   // 두 가닥이 감기는 반지름
const float kTwistRate = 3.5f;      // 길이 1당 감기는 각도 (라디안)
const float kPurple[3] = { 0.80f, 0.55f, 1.00f };
const float kGold[3]   = { 1.00f, 0.80f, 0.45f };
const float kPi = 3.14159265f;

bool  showThread = true;
float unrollT = 0;                  // 켠 뒤 지난 시간

struct V3 { float x, y, z; };
V3 operator+(V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
V3 operator-(V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
V3 operator*(V3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
float Len(V3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
V3 Norm(V3 a) { const float l = Len(a); return l > 1e-6f ? a * (1 / l) : V3{ 0, 0, 0 }; }
V3 Cross(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
float Hash(float n) { const float s = std::sin(n * 12.9898f) * 43758.5453f; return s - std::floor(s); }   // 0~1 의사 난수

void OnUnlock(World& w)
{
    showThread = true; unrollT = 0;
    w.game.ShowMessage("실타래가 풀리며 출구가 열렸습니다! 바닥 위로 빛나는 실을 따라가세요.\nT를 누르면 실을 숨기거나 다시 볼 수 있습니다.", 6.0f);
}

void OnKey(World&, unsigned char key)
{
    if (key != 't') return;
    showThread = !showThread;
    if (showThread) { unrollT = 0; Sound::Play("thread_cast", 0.7f); }   // 다시 켜면 발밑에서 새로 풀려 나간다
}

// 실이 켜져 있는 동안 은은한 실 소리를 반복 (Game이 메뉴·장면 중에는 끈다)
void Update(World& w)
{
    unrollT += w.dt;
    if (showThread) Sound::Loop("thread_loop", 0.25f); else Sound::StopLoop("thread_loop");
}

// 플레이어가 있는 칸에서 출구 칸까지 너비 우선 탐색(BFS)으로 가장 짧은 칸 경로를 찾는다
bool FindPath(const Maze& m, int sc, int sr, int ec, int er, std::vector<int>& path)
{
    const int W = m.Cols(), H = m.Rows();
    std::vector<int> prev(W * H, -1);
    std::queue<int> q;
    q.push(sr * W + sc); prev[sr * W + sc] = sr * W + sc;
    const int dc[4] = { 1, -1, 0, 0 }, dr[4] = { 0, 0, 1, -1 };
    while (!q.empty()) {
        int cur = q.front(); q.pop();
        if (cur == er * W + ec) break;
        for (int k = 0; k < 4; ++k) {
            int c = cur % W + dc[k], r = cur / W + dr[k];
            if (c < 0 || r < 0 || c >= W || r >= H || prev[r * W + c] != -1) continue;
            const char ch = m.At(c, r);   // 가시 구덩이(대쉬)·가짜 벽(투시)은 지나갈 수 있는 길로 본다
            if (ch == '#' || ch == 'B' || ch == 'M') continue;
            prev[r * W + c] = cur; q.push(r * W + c);
        }
    }
    if (prev[er * W + ec] == -1) return false;
    path.clear();
    for (int cur = er * W + ec; ; cur = prev[cur]) { path.push_back(cur); if (prev[cur] == cur) break; }
    return true;
}

// Catmull-Rom 스플라인: 네 점 p0~p3 중 p1→p2 구간의 t(0~1) 위치. 모든 제어점을 지나면서 접선이 이어진다
//   P(t) = 0.5·(2p1 + (−p0 + p2)t + (2p0 − 5p1 + 4p2 − p3)t² + (−p0 + 3p1 − 3p2 + p3)t³)
float CatmullRom(float p0, float p1, float p2, float p3, float t)
{
    return 0.5f * (2 * p1 + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t * t * t);
}

// 화면을 향하는 띠(빌보드 리본): 각 점에서 폭 방향 = 접선 × (점→카메라)
// → 어느 쪽에서 봐도 두께가 일정한 선. colorAt(i)가 점마다 색·밝기를 준다
template <class C>
void Ribbon(const std::vector<V3>& pts, V3 eye, float halfW, C colorAt, bool softEdge)
{
    if (pts.size() < 2) return;
    auto side = [&](size_t i) {
        const V3 t = Norm(pts[std::min(i + 1, pts.size() - 1)] - pts[i > 0 ? i - 1 : 0]);
        return Norm(Cross(t, eye - pts[i])) * halfW;
    };
    if (!softEdge) {
        glBegin(GL_TRIANGLE_STRIP);
        for (size_t i = 0; i < pts.size(); ++i) {
            const V3 s = side(i); colorAt(i, 1.0f);
            const V3 a = pts[i] + s, b = pts[i] - s;
            glVertex3f(a.x, a.y, a.z); glVertex3f(b.x, b.y, b.z);
        }
        glEnd();
        return;
    }
    // 발광: 가운데가 진하고 가장자리로 갈수록 투명 → 양쪽 반을 따로 그린다
    for (float dir : { 1.0f, -1.0f }) {
        glBegin(GL_TRIANGLE_STRIP);
        for (size_t i = 0; i < pts.size(); ++i) {
            const V3 e = pts[i] + side(i) * dir;
            colorAt(i, 1.0f); glVertex3f(pts[i].x, pts[i].y, pts[i].z);
            colorAt(i, 0.0f); glVertex3f(e.x, e.y, e.z);
        }
        glEnd();
    }
}

// 화면을 향하는 작은 빛 (가운데 진하고 가장자리 투명한 원). right·up = 카메라 기준 방향
void Glow(V3 c, float r, V3 right, V3 up, const float col[3], float a)
{
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(col[0], col[1], col[2], a); glVertex3f(c.x, c.y, c.z);
    glColor4f(col[0], col[1], col[2], 0);
    for (int i = 0; i <= 12; ++i) {
        const float t = i * 2 * kPi / 12;
        const V3 p = c + right * (r * std::cos(t)) + up * (r * std::sin(t));
        glVertex3f(p.x, p.y, p.z);
    }
    glEnd();
}

void DrawWorld(World& w)
{
    if (!showThread) return;
    int ec, er, pc, pr;
    if (!w.maze.Find('X', ec, er)) return;
    w.maze.CellOf(w.player.x, w.player.z, pc, pr);
    std::vector<int> path;
    if (!FindPath(w.maze, pc, pr, ec, er, path) || path.size() < 2) return;

    // 1) 제어점: 플레이어 발밑 → 칸 중심들 → 출구 (path는 출구부터 거꾸로 들어 있다)
    std::vector<float> cx, cz;
    cx.push_back(w.player.x); cz.push_back(w.player.z);
    for (int i = (int)path.size() - 2; i >= 0; --i) {
        float x, z; w.maze.CellCenter(path[i] % w.maze.Cols(), path[i] / w.maze.Cols(), x, z);
        cx.push_back(x); cz.push_back(z);
    }

    // 2) 곡선 샘플 + 시작점부터의 누적 길이 s
    std::vector<float> sx, sz, sl;
    const int n = (int)cx.size();
    for (int i = 0; i + 1 < n; ++i) {
        const int i0 = std::max(i - 1, 0), i3 = std::min(i + 2, n - 1);   // 양 끝은 끝점을 한 번 더 써서 곡선이 끝점에서 멈춘다
        for (int k = 0; k < kSamples; ++k) {
            const float t = (float)k / kSamples;
            sx.push_back(CatmullRom(cx[i0], cx[i], cx[i + 1], cx[i3], t));
            sz.push_back(CatmullRom(cz[i0], cz[i], cz[i + 1], cz[i3], t));
        }
    }
    sx.push_back(cx.back()); sz.push_back(cz.back());
    sl.assign(sx.size(), 0);
    for (size_t i = 1; i < sx.size(); ++i) sl[i] = sl[i - 1] + std::hypot(sx[i] - sx[i - 1], sz[i] - sz[i - 1]);

    // 3) 풀려 나가는 길이: 처음 kUnrollTime 동안 0 → 전체 (빠르게 나가다 끝에서 느려지게 smoothstep)
    const float u = std::min(1.0f, unrollT / kUnrollTime), ease = u * u * (3 - 2 * u);
    const float shown = sl.back() * ease;

    // 4) 3D 중심선 (출렁임) + 두 가닥 (나선). 보이는 길이까지만
    const float time = w.time;
    std::vector<V3> center, strandA, strandB;
    std::vector<float> sAt;
    for (size_t i = 0; i < sx.size() && sl[i] <= shown + 1e-4f; ++i) {
        const float s = sl[i];
        const float y = kHover + 0.05f * std::sin(s * 1.3f + time * 1.5f);
        const V3 p{ sx[i], y, sz[i] };
        // 수평 진행 방향과 그 옆 방향
        const size_t a = i > 0 ? i - 1 : 0, b = std::min(i + 1, sx.size() - 1);
        const V3 fwd = Norm(V3{ sx[b] - sx[a], 0, sz[b] - sz[a] });
        const V3 sideV{ -fwd.z, 0, fwd.x }, upV{ 0, 1, 0 };
        const float th = s * kTwistRate + time * 2.0f;
        // 발밑에서 바로 꼬이면 어색하므로 처음 0.6 동안 감기는 반지름을 0에서 키운다
        const float r = kTwistRadius * std::min(1.0f, s / 0.6f);
        center.push_back(p);
        strandA.push_back(p + sideV * (r * std::cos(th)) + upV * (r * std::sin(th)));
        strandB.push_back(p + sideV * (r * std::cos(th + kPi)) + upV * (r * std::sin(th + kPi)));
        sAt.push_back(s);
    }
    if (center.size() < 2) return;

    const V3 eye{ w.player.x, w.player.eyeHeight, w.player.z };
    const float yawR = w.player.yaw * kPi / 180;
    const V3 camRight{ std::cos(yawR), 0, std::sin(yawR) }, camUp{ 0, 1, 0 };
    // 흐르는 빛: 출구 쪽으로 움직이는 밝은 마디 (s가 커지는 쪽으로 time에 따라 이동)
    auto flow = [&](size_t i) { const float v = std::max(0.0f, std::sin(sAt[i] * 0.9f - time * 4.0f)); return 0.55f + 0.45f * v * v * v * v; };
    // 끝부분이 갑자기 끊기지 않도록 보이는 끝 0.5 구간을 흐리게
    auto tail = [&](size_t i) { return std::min(1.0f, (shown - sAt[i]) / 0.5f + (ease >= 1 ? 1.0f : 0.0f)); };

    glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);          // 벽에는 가려지고, 서로는 가리지 않는다
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE);    // 더하기 혼합: 빛나는 실. 안개(검정)가 덮으면 저절로 사라진다

    // 발광 두 겹: 바깥은 넓고 옅게, 안쪽은 좁고 진하게 (보라)
    Ribbon(center, eye, 0.30f, [&](size_t i, float edge) {
        glColor4f(kPurple[0], kPurple[1] * 0.7f, kPurple[2], 0.30f * flow(i) * tail(i) * edge); }, true);
    Ribbon(center, eye, 0.08f, [&](size_t i, float edge) {
        glColor4f(kPurple[0], kPurple[1], kPurple[2], 0.55f * flow(i) * tail(i) * edge); }, true);
    // 두 가닥: 연보라 / 금색
    Ribbon(strandA, eye, 0.022f, [&](size_t i, float) {
        const float f = flow(i) * tail(i); glColor4f(kPurple[0] * f, kPurple[1] * f, kPurple[2] * f, 0.95f); }, false);
    Ribbon(strandB, eye, 0.018f, [&](size_t i, float) {
        const float f = flow(i) * tail(i); glColor4f(kGold[0] * f, kGold[1] * f, kGold[2] * f, 0.9f); }, false);
    // 가운데 가는 심 (밝은 라벤더)
    Ribbon(center, eye, 0.008f, [&](size_t i, float) {
        const float f = flow(i) * tail(i); glColor4f(0.95f * f, 0.85f * f, 1.0f * f, 0.7f); }, false);

    // 반짝이: 길이 0.6마다 하나. 2.5초 주기로 떠올랐다 사라진다 (상태 없이 번호·시간으로 계산)
    for (int k = 0; k * 0.6f < shown; ++k) {
        const float h1 = Hash(k + 0.37f), h2 = Hash(k * 1.7f + 4.1f), h3 = Hash(k * 2.3f + 9.7f);
        const float s = (k + h1) * 0.6f;
        if (s > shown) break;
        const size_t i = std::lower_bound(sAt.begin(), sAt.end(), s) - sAt.begin();
        if (i >= center.size()) break;
        float ph = time / 2.5f + h2; ph -= std::floor(ph);
        const V3 p = center[i] + camRight * ((h3 - 0.5f) * 0.3f) + V3{ 0, ph * 0.35f, 0 };
        Glow(p, 0.035f, camRight, camUp, kGold, 0.8f * std::sin(kPi * ph));
    }

    // 풀리는 중: 실 끝에 반짝이는 별 (빛 + 십자)
    if (ease < 1) {
        const V3 tip = center.back();
        const float tw = 0.8f + 0.2f * std::sin(time * 30.0f);
        Glow(tip, 0.22f * tw, camRight, camUp, kPurple, 0.7f);
        const float white[3] = { 1, 0.95f, 1 };
        Glow(tip, 0.07f, camRight, camUp, white, 1.0f);
        glBegin(GL_TRIANGLES);   // 가는 십자 빛줄기 4개
        for (int k = 0; k < 4; ++k) {
            const float t = k * kPi / 2 + 0.3f;
            const V3 d = camRight * std::cos(t) + camUp * std::sin(t), q = camRight * -std::sin(t) + camUp * std::cos(t);
            glColor4f(1, 0.95f, 1, 0.9f); glVertex3f(tip.x + q.x * 0.012f, tip.y + q.y * 0.012f, tip.z + q.z * 0.012f);
            glVertex3f(tip.x - q.x * 0.012f, tip.y - q.y * 0.012f, tip.z - q.z * 0.012f);
            glColor4f(1, 0.95f, 1, 0); glVertex3f(tip.x + d.x * 0.35f * tw, tip.y + d.y * 0.35f * tw, tip.z + d.z * 0.35f * tw);
        }
        glEnd();
    }
    glPopAttrib();
}

// 화면 오른쪽 아래(음파 게이지 왼쪽) 토글 게이지: 쿨타임 없이 T로 켜고 끈다. 켜져 있으면 보라로 차고 테두리에 빛이 시계 방향으로 돈다, 꺼지면 어둡다
void DrawHud(World& wd, int w, int)
{
    const float k = Hud::K();                                    // 화면 배율 (높이 720 기준)
    Hud::RadialGauge(w - 314 * k, 96 * k, 40 * k, showThread ? 1.0f : 0.0f, kPurple, showThread, "T", "실타래", wd.time, 0, showThread);
}

bool registered = RegisterAbility({ 'T', OnUnlock, Update, OnKey, nullptr, DrawWorld, DrawHud });
}
