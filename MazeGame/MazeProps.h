#pragma once
// 미궁 환경 소품: 뼈 무더기·두개골(바닥)과 거미줄 A·B·C(두 벽과 천장이 만나는 모서리)를 지도에서 자동으로 골라 놓는다.
//   - 모델: Models/bone_pile.item, skull_b.item, web_a~c.item (설계: docs/items/maze-props.md)
//   - 뼈·두개골: 막다른 길(벽 3면) 안쪽 벽 가까이. 두개골은 열린 쪽(통로)을 바라본다
//   - 거미줄: 길 칸에서 이웃한 두 벽이 꺾이는 모서리 중 일부. 모델 기준점 (0, 1, 0)을 천장 모서리에 맞추고 +X·+Z가 방 안을 향하게 Y축으로 돌린다
//   - 어느 칸에 무엇을 놓을지는 칸 좌표의 해시로 정한다 → 지도를 고치지 않아도 되고, 실행할 때마다 같은 자리에 놓인다
//   - 장식이라 충돌·상호작용은 없다. 그림자 퍼즐(K) 근처는 비워 둔다
#include <vector>
#include "ItemModel.h"

class Maze;

class MazeProps {
public:
    void Load();                      // 창(OpenGL)을 만든 뒤 한 번. 파일이 없으면 그 소품만 빠진다
    void Place(const Maze& maze);     // 지도를 불러온 뒤 자리 정하기
    void Draw() const;                // 불투명한 것 (미로를 그린 뒤)

private:
    enum Kind { Bones, Skull, WebA, WebB, WebC, KindCount };
    struct Prop { Kind kind; float x, y, z, yaw, scale; };
    ItemModel models[KindCount];
    std::vector<Prop> props;
};
