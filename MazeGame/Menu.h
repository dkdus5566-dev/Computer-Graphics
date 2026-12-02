#pragma once
// 메뉴 화면 그리기 (시작 화면·일시정지·설정·확인창 공용). 2D, 왼쪽 아래 0,0 / 픽셀 단위 직교 투영에서 호출
// 무엇을 고르면 무슨 일이 일어나는지는 Game.cpp가 정한다. 여기서는 그리기와 마우스 위치 판정만 한다.
#include <string>
#include <vector>

namespace Menu {

struct Entry {
    std::string label;
    std::string value;          // 비어 있지 않으면 오른쪽에 "◀ 값 ▶" (←·→로 바꾸는 설정 항목)
    bool enabled = true;        // false면 흐리게, 고를 수 없음
};

// 그린 메뉴의 위치 (마우스 판정용)
struct Layout {
    float x = 0, top = 0, w = 0, rowH = 0;
    int count = 0;
};

// 청동 패널에 제목, (있으면) 설명, 항목 목록, 아래 조작 안내를 그린다. selected 줄은 강조
// 패널 가운데 높이는 cy (음수면 화면 가운데). 제목이 비어 있으면 제목 줄을 빼고 그린다
Layout Draw(int w, int h, const std::string& title, const std::string& body,
            const std::vector<Entry>& entries, int selected, const std::string& footer, float cy = -1);

// 마우스 (x, y) — 왼쪽 아래 0,0 — 가 몇 번째 항목 위인가. 없으면 −1
int HitTest(const Layout& l, float x, float y);

// 화면 전체를 어둡게 덮는다 (일시정지 뒤 배경)
void Dim(int w, int h, float alpha);

}
