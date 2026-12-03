#pragma once
// 1인칭 플레이어: 위치, 시선 방향, 이동과 벽 충돌, 카메라(View 행렬)
class Maze;

class Player {
public:
    float x = 0, z = 0;             // 바닥 위 위치 (y는 eyeHeight로 고정)
    float yaw = 90, pitch = 0;      // 도(degree). yaw 0 = −z 방향, 90 = +x 방향. pitch 위쪽이 +
    float eyeHeight = 1.15f;
    float radius = 0.30f;           // 위에서 본 몸통 원의 반지름 (충돌용)
    float speed = 3.4f;             // 초당 이동 거리
    float mouseSensitivity = 0.12f; // 마우스 1픽셀당 회전 각도 (도)
    float speedMultiplier = 1.0f;   // 능력(대쉬 등)이 바꾸는 배율
    float turnSpeed = 110.0f;       // 방향키 회전 속도 (도/초)
    float fov = 70.0f;              // 세로 시야각 (Projection). 능력이 잠깐 바꾸고 fovBase로 되돌린다
    float fovBase = 70.0f;          // 설정에서 고른 기본 시야각

    // 헤드 밥(걸을 때 머리 흔들림): 실제로 움직인 거리만큼 걸음 위상이 나아간다
    bool  bobEnabled = true;        // 설정 "화면 흔들림"
    float bobPhase = 0;             // 걸음 위상 (라디안). 한 걸음 = π
    float bobAmount = 0;            // 흔들림 세기 0 ~ 1.4 (걷는 속도에 비례, 부드럽게 따라감)

    // 앞쪽 방향 (바닥 평면, 단위 벡터)
    void Forward(float& dx, float& dz) const;

    // (dx, dz)만큼 이동. 한 번에 멀리 가면 벽을 뚫을 수 있으므로 작은 단계로 나누고,
    // 단계마다 x와 z를 따로 검사해 막힌 축만 멈춘다 → 벽을 따라 미끄러진다.
    void Move(const Maze& maze, float dx, float dz);

    // 이번 프레임에 움직인 거리 dist로 헤드 밥을 갱신한다 (벽에 막히면 dist가 0이라 흔들리지 않는다)
    void UpdateBob(float dist, float dt);
    // 헤드 밥으로 생기는 눈 위치 변화: 위아래 dy, 오른쪽으로 side, 고개 기울기 roll(도)
    void BobOffset(float& dy, float& side, float& roll) const;

    // 현재 모델뷰 행렬에 카메라 변환(gluLookAt)을 곱한다 (헤드 밥 포함)
    void ApplyCamera() const;
};
