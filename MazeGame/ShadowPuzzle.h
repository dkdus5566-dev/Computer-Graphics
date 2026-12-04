#pragma once
// 그림자 퍼즐: 지도의 K 칸 단상 위에 열쇠 부품들이 흩어진 조형물이 떠 있고, 화로 불빛이 조형물 그림자를 뒤쪽 벽에 비춘다.
// 조형물을 돌려(A D 좌우, W S 앞뒤) 그림자가 열쇠 모양이 되면 풀린다 → 조각이 모여 진짜 열쇠가 된다.
//
// 원리 (발표용)
//  1) 평면 투영 그림자: 점광원 L과 벽 평면 P(ax + by + cz + d = 0)로 만든 행렬
//         M = (P·L) I − L Pᵀ        (4×4, L = (lx, ly, lz, 1))
//     을 곱하고 조형물을 다시 그리면, 모든 정점이 "L에서 정점으로 가는 직선이 벽과 만나는 점"으로 납작하게 옮겨진다.
//     이 그림자는 스텐실로 벽 면 안에만, 한 번씩만 칠한다 (겹친 곳이 두 번 진해지지 않게).
//  2) 흩어진 조형물: 부품마다 광원 L을 중심으로 t배 닮음 변환(T(L)·S(t)·T(−L))을 한다.
//     L에서 나온 같은 직선 위의 점은 벽에서 같은 점으로 투영되므로, 정답 각도에서는 부품이 어디로 흩어져 있든
//     그림자가 조립된 열쇠와 똑같다. 다른 각도에서는 크기·거리가 제각각인 조각 그림자가 된다.
//  3) 풀리면 t를 1로 줄여 조각을 모은다 (그동안 그림자는 그대로).
#include "ItemModel.h"
#include "Maze.h"
#include "Vec3.h"

class ShadowPuzzle {
public:
    // 지도의 K 칸을 찾아 벽(1~2칸 앞)·화로 자리를 정한다. 놓을 수 없으면 false (그러면 열쇠는 처음부터 단상 위에)
    bool Setup(const Maze& maze, const ItemModel* key, float pedestalTop);
    void Reset();                        // 흩어진 처음 상태
    void SetSolved();                    // 저장 불러오기·개발자 모드: 이미 풀려 열쇠가 된 상태
    bool Ready() const  { return ready; }
    bool Active() const { return active; }   // 퍼즐 화면(시점 고정)인가
    bool Solved() const { return solved; }
    bool Merged() const { return merge >= 1.0f; }
    void Enter() { if (ready && !solved) active = true; }
    void Leave() { active = false; }

    enum class Event { None, Solved, Merged };
    Event Update(float dt, int turn, int tilt);   // turn: −1 왼쪽 / +1 오른쪽, tilt: −1 / +1 (퍼즐 화면이 아니면 0)
    void SetupLight(float time) const;   // 카메라를 곱한 뒤: 화로 불빛 (GL_LIGHT2)
    void ApplyCamera() const;            // 퍼즐 화면 시점: 화로 바로 앞 옆에서 조형물과 벽을 함께 본다
    void Draw(float time) const;         // 화로·조형물·벽의 빛과 그림자 (불투명한 것을 다 그린 뒤)

    float x = 0, z = 0;                  // 단상 중심 (K 칸 중심)
    float bx = 0, bz = 0;                // 화로 위치
    float yaw = 0, pitch = 0;            // 조형물 회전 (둘 다 0이면 정답)

private:
    void DrawSculpture() const;          // 지금 회전·모인 정도로 부품을 그린다
    void WallQuad() const;               // 그림자가 생기는 벽 면 (한 칸 너비)
    const ItemModel* key = nullptr;
    bool  ready = false, active = false, solved = false;
    float merge = 0;                     // 0 흩어짐 → 1 열쇠로 모임
    float dx = 0, dz = 0;                // 단상에서 벽 쪽 방향 (단위)
    float wallDist = 0;                  // 단상 중심에서 벽 면까지
    float wallHeight = 2.6f, cell = 2.0f;
    Vec3  L, S;                          // 광원(불꽃), 조형물 중심
    float plane[4] = {};                 // 벽 평면 (법선은 방 안쪽)
    float shadowMat[16] = {};            // 평면 투영 행렬 (열 우선)
    float keyScale = 1, keyYaw = 0;      // 열쇠를 조형물 크기·방향으로
    Vec3  keyCenter;
};
