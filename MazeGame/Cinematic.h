#pragma once
// 벽화 컨셉 시네마틱: 이미지 + 한글 자막을 페이드 인·아웃으로 보여 준다 (오프닝·엔딩 공용)
//   대본: Story/<이름>.txt (형식은 파일 맨 위 설명)
//   - 장면 사이: 이전 그림이 검게 사라진 뒤 다음 그림이 나타난다 (겹치지 않음)
//   - 장면 안: 천천히 확대·이동 (켄 번스 효과) + 회반죽 균열·문양 띠·가장자리 어둡게 → 벽화 느낌
//   - 자막: 덩어리마다 페이드 인 → 유지 → 페이드 아웃. Space/Enter로 넘기고, Space를 1초 길게 누르면 건너뛴다 (Game이 잰다)
//   - 자막 없는 장면: 그림만 잠시 보여 주고 다음 장면으로 (유물 복원 장면처럼 그림만 있는 대본)
//   - pace: 재생 빠르기 배율 (1 = 오프닝, 2.2면 모든 연출이 2.2배 빨리 흐른다)
//   - plain: 장면 제목·자막과 회반죽(금·얼룩) 효과 없이 그림만 (유물 복원 장면). 오른쪽 아래 조작 안내는 "길게 눌러 건너뛰기"만
// 글자는 TextRender(Noto Serif KR, GDI+로 그린 텍스처)로 만든다.
#include <string>
#include <vector>
#include "TextRender.h"

class Cinematic {
public:
    // 창(OpenGL)을 만든 뒤 호출. 실패하면 false
    bool Load(const char* scriptPath, float pace = 1.0f, bool plain = false);
    void Start();
    void Update(float dt);
    void Draw(int w, int h);
    void Next();                         // 다음 자막으로 (자막 없는 장면이면 다음 그림으로)
    void Skip();                         // 끝까지 건너뛰기 (검은 화면으로 페이드)
    bool Running() const { return running; }
    // 건너뛰기 원: Space를 길게 누르는 동안 Game이 매 프레임 넘긴다 (fill 0~1, alpha 0이면 안 보임). 조작 안내 글자 바로 오른쪽에 그린다
    void SetSkipRing(float fill, float alpha) { skipFill = fill; skipAlpha = alpha; }
    bool Loaded() const { return !scenes.empty(); }

private:
    using TextTex = TextImage;           // 글자 그림 텍스처와 픽셀 크기 (TextRender.h)
    struct Block { std::wstring speaker, text; bool big = false; float duration = 4; TextTex tex; };
    struct Scene { std::wstring title; unsigned image = 0; TextTex titleTex; std::vector<Block> blocks; };

    std::vector<Scene> scenes;
    TextTex hint;
    unsigned plaster = 0, band = 0;      // 벽화 효과용 텍스처 (회반죽, 그리스 문양 띠)

    bool  running = false, skipping = false;
    bool  finishing = false;             // 마지막 장면까지 끝나 검은 화면으로 사라지는 중
    float pace = 1;                      // 재생 빠르기 배율
    bool  plain = false;                 // 글자·회반죽 효과 없이 그림만
    float skipFill = 0, skipAlpha = 0;   // 건너뛰기 원 (SetSkipRing)
    int   scene = 0, block = 0;
    float blockTime = 0, sceneTime = 0, total = 0;
    float fadeOut = 0;                   // 끝날 때 검은 화면으로 (0 → 1)
    int   prevScene = -1; float crossfade = 1;   // 장면 전환 진행도 (0 → 1)
    float prevSceneTime = 0;             // 이전 장면이 끝날 때까지 흐른 시간 (전환 중에도 확대·이동을 이어 간다)

    void Advance();                      // 다음 자막 덩어리 / 다음 장면 / 끝
    void NextScene();                    // 다음 장면 / 끝
    void DrawImage(int s, float alpha, float t, int w, int h);
    void DrawLabel(const TextTex& t, float cx, float y, float scale, float alpha, bool center);
};
