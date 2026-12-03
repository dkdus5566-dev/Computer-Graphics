#pragma once
// 플레이 화면 HUD 공용 그리기 도우미 (2D, 왼쪽 아래 0,0 / 픽셀 단위 직교 투영에서 호출)
// 스타일: 어두운 반투명 패널 + 청동 테두리, 키 모양 배지, 시계 방향으로 차는 원형 게이지, 화자 이름표가 있는 대화창
// (Dark Deception의 HUD 구성 — 정보가 한 패널 안에 모이고, 아래 띠에 목표 문장 — 을 참고해 우리 게임 분위기로 다시 그림)
#include <string>

namespace Hud {

// 화면 배율: 모든 HUD 크기는 높이 720 기준 픽셀로 정하고 K()를 곱한다 (Game::DrawHud가 매 프레임 SetScale(h / 720))
void  SetScale(float k);
float K();

// 청동 테두리 패널. (x, y)는 왼쪽 아래
void Panel(float x, float y, float w, float h, float alpha = 0.72f);

// 원 채우기 / 고리
void Disc(float cx, float cy, float r, int seg = 40);
void Ring(float cx, float cy, float r0, float r1, int seg = 40);

// 키 모양 배지 (예: "E", "Q", "Shift"). 왼쪽 아래 (x, y), 높이 size(픽셀, 이미 배율 적용). 배지 폭을 돌려준다
float KeyBadge(float x, float y, const std::string& key, float size = 26.0f);

// 가운데 정렬 "키 배지 + 설명" (예: [E] 유물 줍기). y는 줄의 아래쪽
void KeyHint(float cx, float y, const std::string& key, const std::string& text);

// 능력 게이지: 시계 방향으로 fill(0~1)만큼 찬다. ready면 테두리가 맥박처럼 빛난다. 가운데 키, 아래 이름
// cx, cy, r는 화면 픽셀 (부르는 쪽에서 K()를 곱해 넘긴다). 글자·테두리 두께는 안에서 K()로 키운다
// cooldownLeft > 0이면 쿨타임 표시 (LoL 스킬 아이콘처럼): 아직 남은 부분을 회색 부채꼴로 덮고 12시부터 시계 방향으로 걷히며,
//   가운데에는 키 대신 남은 초 (1초 이상은 올림한 정수, 1초 미만은 소수 한 자리)
// active면 켜져 있는 능력 표시 (토글): 테두리를 따라 빛 한 줄기가 꼬리를 끌며 시계 방향으로 돈다
void RadialGauge(float cx, float cy, float r, float fill, const float rgb[3], bool ready, const std::string& key, const std::string& label, float time,
                 float cooldownLeft = 0, bool active = false);

// 대화창: 아래 가운데. speaker가 비어 있지 않으면 왼쪽 위 이름표. alpha로 페이드
void Dialog(int w, int h, const std::string& speaker, const std::string& text, float alpha);

}
