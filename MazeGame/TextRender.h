#pragma once
// 게임 전체 글자: Noto Serif KR(Fonts/NotoSerifKR-*.ttf, SIL OFL 1.1)로 한글·영문을 그린다.
// GLUT 글꼴은 한글이 없어서, Windows GDI+로 글자를 그림(텍스처)으로 만든 뒤 사각형에 붙인다.
// 같은 글자·크기는 한 번만 만들어 두고 다시 쓴다 (캐시).
#include <string>

struct TextImage { unsigned id = 0; int w = 0, h = 0; };   // 글자 그림 텍스처와 픽셀 크기

namespace TextRender {

bool Init();   // 창(OpenGL)을 만든 뒤 한 번. 폰트 파일이 없으면 맑은 고딕으로 대신한다

// 2D 화면(왼쪽 아래 0,0 / 픽셀 단위)에 글자를 그린다. 색은 r,g,b,a. align: 0 왼쪽, 1 가운데, 2 오른쪽
// y는 글자 줄의 아래쪽. 한 번 만든 글자 그림은 캐시에 남는다
void  Draw(const std::string& utf8, float x, float y, float sizePx, float r, float g, float b, float a = 1.0f, int align = 0, bool bold = false);
float Width(const std::string& utf8, float sizePx, bool bold = false);   // 그렸을 때 폭 (픽셀)

// 여러 줄 자막 그림: 화자 이름(금색, 굵게) + 본문(fillArgb 색). maxW 폭에서 줄바꿈. 시네마틱에서 쓴다
TextImage Make(const std::wstring& speaker, const std::wstring& text, float sizePx, int maxW, bool center, unsigned fillArgb, bool bold = false);

std::wstring Widen(const std::string& utf8);

// RGBA 배열 → OpenGL 텍스처 (NPOT 지원이면 그대로, 아니면 밉맵으로 크기 맞춤)
unsigned Upload(int w, int h, const unsigned char* rgba, bool repeat);

}
