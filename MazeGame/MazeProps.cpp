#include "MazeProps.h"
#include <GL/freeglut.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "Maze.h"

namespace {
const float kBonesWidth  = 0.78f;   // 뼈 무더기 가로·세로 중 긴 쪽 (모델은 약 1.06)
const float kSkullHeight = 0.28f;   // 두개골 높이 (모델은 1)
const float kWebScale[2] = { 0.72f, 0.95f };   // 거미줄 크기 범위 (모델 한 변 1.42 → 벽을 따라 약 1.0~1.35, 칸 = 2)
const int   kWebEvery    = 4;       // 모서리 4곳 중 약 1곳에 거미줄
const float kPi          = 3.14159265f;

// 칸 좌표로 만든 해시: 같은 지도면 항상 같은 값 (소품 자리·종류·회전을 정한다)
unsigned Hash(int c, int r, int salt)
{
    unsigned h = (unsigned)c * 73856093u ^ (unsigned)r * 19349663u ^ (unsigned)salt * 83492791u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return h;
}
float Hash01(int c, int r, int salt) { return (Hash(c, r, salt) & 0xFFFF) / 65535.0f; }
}

void MazeProps::Load()
{
    static const char* kFiles[KindCount] = { "Models/bone_pile.item", "Models/skull_b.item",
                                             "Models/web_a.item", "Models/web_b.item", "Models/web_c.item" };
    for (int i = 0; i < KindCount; ++i) models[i].Load(kFiles[i]);
}

void MazeProps::Place(const Maze& maze)
{
    props.clear();
    const float cell = maze.cell, half = cell / 2;
    auto Wall = [&](int c, int r) { return maze.At(c, r) == '#'; };   // 진짜 벽만 (가짜 벽·창살·출구 제외)
    int kc = -100, kr = -100; maze.Find('K', kc, kr);                  // 그림자 퍼즐: 벽에 그림자를 비추므로 주변은 비운다
    int bones = 0, skulls = 0, webs = 0;

    for (int r = 0; r < maze.Rows(); ++r) {
        for (int c = 0; c < maze.Cols(); ++c) {
            if (maze.At(c, r) != '.') continue;
            if (std::abs(c - kc) <= 3 && std::abs(r - kr) <= 2) continue;
            float cx, cz; maze.CellCenter(c, r, cx, cz);

            // 1) 막다른 길: 열린 방향 하나 (ox, oz). 안쪽 벽 가까이에 뼈 무더기 또는 두개골 (가끔 둘 다)
            const int dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
            int open = 0, ox = 0, oz = 0;
            for (auto& d : dirs) if (!Wall(c + d[0], r + d[1])) { ++open; ox = d[0]; oz = d[1]; }
            if (open == 1) {
                const unsigned pick = Hash(c, r, 1) % 5;           // 0~2 뼈, 3 두개골, 4 둘 다
                const float face = std::atan2((float)ox, (float)oz) * 180.0f / kPi;   // 열린 쪽을 보는 각도 (모델 앞 = +Z)
                const float px = -(float)oz, pz = (float)ox;      // 열린 방향에 수직 (옆으로 비켜 놓기)
                if (pick != 3) {
                    const float side = pick == 4 ? -0.35f : 0.0f;
                    props.push_back({ Bones, cx - ox * 0.42f + px * side, 0, cz - oz * 0.42f + pz * side,
                                      Hash01(c, r, 2) * 360.0f, 1.0f });
                    ++bones;
                }
                if (pick >= 3) {
                    const float side = pick == 4 ? 0.38f : 0.0f;
                    props.push_back({ Skull, cx - ox * 0.55f + px * side, 0, cz - oz * 0.55f + pz * side,
                                      face + (Hash01(c, r, 3) - 0.5f) * 50.0f, 1.0f });
                    ++skulls;
                }
            }

            // 2) 모서리: 이웃한 두 벽(x쪽 sx, z쪽 sz)이 만나는 곳. 방 안 방향은 (−sx, −sz)
            //    Y축 θ 회전은 X → (cosθ, 0, −sinθ), Z → (sinθ, 0, cosθ) 이므로
            //    (sx, sz) = (−1,−1) 0°, (−1,+1) 90°, (+1,+1) 180°, (+1,−1) 270° 이면 모델의 +X·+Z가 방 안을 향한다
            for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) {
                if (!Wall(c + sx, r) || !Wall(c, r + sz)) continue;
                const int salt = 10 + (sx + 1) + (sz + 1) / 2;    // 모서리마다 다른 값
                if (Hash(c, r, salt) % kWebEvery) continue;
                const float yaw = sx < 0 ? (sz < 0 ? 0.0f : 90.0f) : (sz > 0 ? 180.0f : 270.0f);
                const float inset = 0.004f;                       // 벽·천장과 겹쳐 깜빡이지 않게 아주 조금 안쪽
                const float k = kWebScale[0] + (kWebScale[1] - kWebScale[0]) * Hash01(c, r, salt + 7);
                const Kind kind = (Kind)(WebA + Hash(c, r, salt + 3) % 3);
                props.push_back({ kind, cx + sx * (half - inset), maze.wallHeight - inset, cz + sz * (half - inset), yaw, k });
                ++webs;
            }
        }
    }
    printf("환경 소품: 뼈 무더기 %d, 두개골 %d, 거미줄 %d\n", bones, skulls, webs);
}

void MazeProps::Draw() const
{
    for (const Prop& p : props) {
        const ItemModel& m = models[p.kind];
        if (!m.Loaded()) continue;
        const Vec3& a = m.boundsMin; const Vec3& b = m.boundsMax;
        glPushMatrix();
        glTranslatef(p.x, p.y, p.z);
        glRotatef(p.yaw, 0, 1, 0);
        if (p.kind == Bones) {            // 가운데를 칸 위치, 바닥에 눕힌다
            const float k = kBonesWidth / std::max(std::max(b.x - a.x, b.z - a.z), 1e-4f);
            glScalef(k, k, k);
            glTranslatef(-(a.x + b.x) / 2, -a.y, -(a.z + b.z) / 2);
        } else if (p.kind == Skull) {     // 바닥에 놓고 가운데 기준으로 돌린다
            const float k = kSkullHeight / std::max(b.y - a.y, 1e-4f);
            glScalef(k, k, k);
            glTranslatef(-(a.x + b.x) / 2, -a.y, -(a.z + b.z) / 2);
        } else {                          // 거미줄: 기준점 (0, 1, 0)을 천장 모서리에, 크기는 기준점 고정 균일 배율
            glScalef(p.scale, p.scale, p.scale);
            glTranslatef(0, -1, 0);
        }
        m.DrawOpaque();
        glPopMatrix();
    }
}
