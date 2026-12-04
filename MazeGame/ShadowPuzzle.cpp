#include "ShadowPuzzle.h"
#include <GL/freeglut.h>
#include <algorithm>
#include <cmath>

namespace {
// 부품마다 광원 중심 닮음 변환 배율 (부품 순서: 고리 3, 자루, 날, 이빨 2). 1보다 크면 벽 쪽으로 커지고, 작으면 불 쪽으로 작아진다
const float kT[] = { 0.72f, 1.30f, 1.00f, 0.84f, 1.20f, 1.34f, 0.78f };
const float kTurnSpeed = 70.0f, kTiltSpeed = 50.0f;   // 도/초
const float kTolerance = 6.0f;                        // 정답 허용 각도 (도)
const float kMergeTime = 1.5f;                        // 조각이 모이는 시간 (초)
const float kKeyHeight = 0.8f;                        // 조형물(열쇠) 높이
const float kLightBack = 2.2f;                        // 단상 중심에서 화로까지 (벽 반대쪽)

float Wrap180(float a) { while (a > 180) a -= 360; while (a < -180) a += 360; return a; }
float Ease(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3 - 2 * t); }
}

bool ShadowPuzzle::Setup(const Maze& maze, const ItemModel* keyModel, float pedestalTop)
{
    ready = false;
    key = keyModel;
    int c, r;
    if (!key || !key->Loaded() || key->PartCount() == 0 || !maze.Find('K', c, r)) return false;
    maze.CellCenter(c, r, x, z);
    cell = maze.cell; wallHeight = maze.wallHeight;
    // 벽 쪽 방향 고르기: 그쪽으로 1~2칸 안에 벽이 있고, 반대쪽은 2칸 이상 길이 열려 있어야 화로와 시점이 들어간다.
    // 벽이 멀수록(그림자가 클수록) 좋다
    const int dc[4] = { -1, 0, 1, 0 }, dr[4] = { 0, -1, 0, 1 };
    int best = -1, bestRun = 0;
    for (int k = 0; k < 4; ++k) {
        int run = 0; while (run < 3 && !maze.IsSolid(c + dc[k] * (run + 1), r + dr[k] * (run + 1))) ++run;
        if (run > 1) continue;                                         // 벽이 2칸 안에 없다
        int back = 0; while (back < 3 && !maze.IsSolid(c - dc[k] * (back + 1), r - dr[k] * (back + 1))) ++back;
        if (back < 2) continue;
        if (best < 0 || run > bestRun) { best = k; bestRun = run; }
    }
    if (best < 0) return false;
    dx = (float)dc[best]; dz = (float)dr[best];
    wallDist = (bestRun + 0.5f) * cell;

    S = Vec3(x, pedestalTop + 0.08f + kKeyHeight / 2, z);              // 단상 위에 떠 있는 조형물 중심
    bx = x - dx * kLightBack; bz = z - dz * kLightBack;
    L = Vec3(bx, 1.30f, bz);                                           // 화로 불꽃
    // 벽 평면: 법선 n = −d (방 안쪽), 벽 위의 점 Pw = 단상 중심 + d·wallDist → n·p − n·Pw = 0
    const Vec3 n(-dx, 0, -dz), pw(x + dx * wallDist, 0, z + dz * wallDist);
    plane[0] = n.x; plane[1] = n.y; plane[2] = n.z; plane[3] = -Dot(n, pw);
    // 평면 투영 행렬 M = (P·L) I − L Pᵀ, 열 우선: m[col*4 + row] = dot·δ(row,col) − L[row]·P[col]
    const float l[4] = { L.x, L.y, L.z, 1 };
    const float dot = plane[0] * l[0] + plane[1] * l[1] + plane[2] * l[2] + plane[3] * l[3];
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row) shadowMat[col * 4 + row] = (row == col ? dot : 0.0f) - l[row] * plane[col];
    // 열쇠 조립 모델: 높이 kKeyHeight, 중심이 원점, 넓은 면(모델의 z)이 벽을 향하게 (y축으로 yaw 회전: (0,0,1) → (sin, 0, cos) = −d)
    const Vec3& a = key->boundsMin; const Vec3& b = key->boundsMax;
    keyScale = kKeyHeight / std::max(b.y - a.y, 1e-4f);
    keyCenter = Vec3((a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2);
    keyYaw = std::atan2(-dx, -dz) * 180.0f / (float)M_PI;
    ready = true;
    Reset();
    return true;
}

void ShadowPuzzle::Reset()
{
    active = false; solved = false; merge = 0;
    yaw = 70.0f; pitch = 35.0f;                                        // 흩어져 보이는 처음 각도
}

void ShadowPuzzle::SetSolved()
{
    active = false; solved = true; merge = 1.0f; yaw = pitch = 0;
}

ShadowPuzzle::Event ShadowPuzzle::Update(float dt, int turn, int tilt)
{
    if (!ready) return Event::None;
    if (!solved) {
        if (!active) return Event::None;
        yaw = Wrap180(yaw + turn * kTurnSpeed * dt);
        pitch = std::clamp(pitch + tilt * kTiltSpeed * dt, -80.0f, 80.0f);
        if (std::fabs(yaw) < kTolerance && std::fabs(pitch) < kTolerance) { solved = true; return Event::Solved; }
        return Event::None;
    }
    if (merge >= 1.0f) return Event::None;
    // 풀린 뒤: 남은 각도를 0으로 맞추면서 조각을 모은다
    const float k = std::min(1.0f, dt * 6.0f);
    yaw -= yaw * k; pitch -= pitch * k;
    merge = std::min(1.0f, merge + dt / kMergeTime);
    if (merge >= 1.0f) { yaw = pitch = 0; active = false; return Event::Merged; }
    return Event::None;
}

void ShadowPuzzle::SetupLight(float time) const
{
    if (!ready) return;
    const float f = 0.88f + 0.12f * std::sin(time * 13.0f) * std::sin(time * 5.7f);
    GLfloat p[] = { L.x, L.y, L.z, 1 }, d[] = { 1.0f * f, 0.62f * f, 0.30f * f, 1 }, zero[] = { 0, 0, 0, 1 };
    glEnable(GL_LIGHT2);
    glLightfv(GL_LIGHT2, GL_POSITION, p); glLightfv(GL_LIGHT2, GL_DIFFUSE, d); glLightfv(GL_LIGHT2, GL_SPECULAR, zero);
    glLightf(GL_LIGHT2, GL_CONSTANT_ATTENUATION, 0.6f);
    glLightf(GL_LIGHT2, GL_QUADRATIC_ATTENUATION, 0.12f);
}

void ShadowPuzzle::ApplyCamera() const
{
    const float px = -dz, pz = dx;                                     // 옆 방향 (화로가 화면 가운데를 가리지 않게 조금 비켜 선다)
    const float ex = x - dx * 1.9f + px * 0.7f, ez = z - dz * 1.9f + pz * 0.7f;   // 화로 바로 앞 옆
    gluLookAt(ex, 1.5, ez, x + dx * wallDist, 1.3, z + dz * wallDist, 0, 1, 0);
}

// 부품 i의 변환 (오른쪽부터 적용):
//   열쇠 조립 위치(정답일 때 단상 위) → 광원 L 중심 t배 닮음 변환(흩어짐) → 조형물 중심 S 둘레 회전(yaw, pitch)
void ShadowPuzzle::DrawSculpture() const
{
    const float ax = dz, az = -dx;                                     // 앞뒤 기울이기 축: 벽 방향에 수직인 수평축
    const int n = key->PartCount();
    for (int i = 0; i < n; ++i) {
        const float t0 = kT[i % (sizeof(kT) / sizeof(kT[0]))];
        const float t = t0 + (1.0f - t0) * Ease(merge);
        glPushMatrix();
        glTranslatef(S.x, S.y, S.z); glRotatef(yaw, 0, 1, 0); glRotatef(pitch, ax, 0, az); glTranslatef(-S.x, -S.y, -S.z);
        glTranslatef(L.x, L.y, L.z); glScalef(t, t, t); glTranslatef(-L.x, -L.y, -L.z);
        glTranslatef(S.x, S.y, S.z); glRotatef(keyYaw, 0, 1, 0); glScalef(keyScale, keyScale, keyScale);
        glTranslatef(-keyCenter.x, -keyCenter.y, -keyCenter.z);
        key->DrawSinglePart(i);
        glPopMatrix();
    }
}

void ShadowPuzzle::WallQuad() const
{
    const float px = -dz, pz = dx, h = cell / 2;                       // 벽 면의 가로 방향
    const float wx = x + dx * (wallDist - 0.002f), wz = z + dz * (wallDist - 0.002f);   // 벽에서 아주 조금 방 안쪽
    glBegin(GL_QUADS);
    glVertex3f(wx - px * h, 0, wz - pz * h); glVertex3f(wx + px * h, 0, wz + pz * h);
    glVertex3f(wx + px * h, wallHeight, wz + pz * h); glVertex3f(wx - px * h, wallHeight, wz - pz * h);
    glEnd();
}

void ShadowPuzzle::Draw(float time) const
{
    if (!ready) return;
    const float f = 0.9f + 0.1f * std::sin(time * 13.0f) * std::sin(time * 5.7f);
    // 1) 화로: 쇠 받침대·그릇 (조명 받음)
    GLUquadric* q = gluNewQuadric();
    glPushMatrix();
    glTranslatef(bx, 0, bz);
    glColor3f(0.20f, 0.16f, 0.12f);
    glPushMatrix(); glRotatef(-90, 1, 0, 0); gluCylinder(q, 0.22, 0.05, 0.10, 16, 1); glPopMatrix();          // 발
    glPushMatrix(); glRotatef(-90, 1, 0, 0); gluCylinder(q, 0.05, 0.04, 1.06, 12, 1); glPopMatrix();          // 기둥
    glPushMatrix(); glTranslatef(0, 1.02f, 0); glRotatef(-90, 1, 0, 0);
    gluDisk(q, 0, 0.08, 16, 1); gluCylinder(q, 0.08, 0.20, 0.16, 16, 1); glPopMatrix();                       // 그릇
    // 2) 불꽃: 조명 없이 더하기 혼합 (겹칠수록 밝게)
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
    glDisable(GL_LIGHTING); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDepthMask(GL_FALSE);
    for (int k = 0; k < 3; ++k) {
        glColor4f(1.0f, 0.45f + 0.18f * k, 0.12f + 0.12f * k, 0.55f);
        glPushMatrix(); glTranslatef(0, 1.12f, 0); glRotatef(-90, 1, 0, 0);
        glutSolidCone(0.15 - 0.04 * k, (0.34 - 0.08 * k) * f, 12, 1);
        glPopMatrix();
    }
    glPopAttrib();
    glPopMatrix();
    gluDeleteQuadric(q);

    // 3) 조형물 (모두 모인 뒤에는 Game이 진짜 열쇠를 그린다)
    if (!Merged()) DrawSculpture();

    // 4) 벽: 화로 빛 원 + 그림자. 스텐실 1 = 보이는 벽 면, 2 = 그 위에 그림자가 떨어진 곳
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D);
    glEnable(GL_STENCIL_TEST); glClearStencil(0); glClear(GL_STENCIL_BUFFER_BIT);
    glDepthMask(GL_FALSE);
    // 4-1) 보이는 벽 면만 스텐실 1 (깊이 검사를 켜 두어 조형물·단상에 가린 곳은 빠진다)
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glEnable(GL_DEPTH_TEST); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1, -2);
    glStencilFunc(GL_ALWAYS, 1, 0xFF); glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    WallQuad();
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDisable(GL_DEPTH_TEST);
    // 4-2) 화로 빛 원: 조형물을 벽에 투영한 자리 Q 둘레로 가운데가 밝은 원 (더하기 혼합)
    const Vec3 n(plane[0], plane[1], plane[2]);
    const float u = -(Dot(n, L) + plane[3]) / std::min(Dot(n, S - L), -1e-4f);   // L + u(S − L)이 벽 위
    const Vec3 Q = L + (S - L) * u + n * 0.003f;
    const float px = -dz, pz = dx;
    glStencilFunc(GL_EQUAL, 1, 0xFF); glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    const float glow = (solved ? 0.75f : 0.5f) * f, rad = 1.6f;
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(1.0f, solved ? 0.80f : 0.70f, solved ? 0.45f : 0.38f, glow); glVertex3f(Q.x, Q.y, Q.z);
    glColor4f(1.0f, 0.6f, 0.3f, 0.0f);
    for (int k = 0; k <= 40; ++k) {
        const float a = k / 40.0f * 6.2831853f, cx = std::cos(a) * rad, cy = std::sin(a) * rad * 0.85f;
        glVertex3f(Q.x + px * cx, Q.y + cy, Q.z + pz * cx);
    }
    glEnd();
    if (!Merged()) {
        // 4-3) 그림자 모양만 스텐실 1 → 2 (색은 쓰지 않음). 한 픽셀에 여러 번 겹쳐도 처음 한 번만 2가 된다
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        glStencilFunc(GL_EQUAL, 1, 0xFF); glStencilOp(GL_KEEP, GL_KEEP, GL_INCR);
        glPushMatrix(); glMultMatrixf(shadowMat); DrawSculpture(); glPopMatrix();
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        // 4-4) 스텐실 2인 곳을 어둡게 한 번 칠한다
        glStencilFunc(GL_EQUAL, 2, 0xFF); glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.03f, 0.022f, 0.015f, 0.85f);
        WallQuad();
    }
    glPopAttrib();
}
