#pragma once
#include <string>

namespace HudText {
enum class Size { Small, Body, Title };
void Draw(float x, float y, const std::string& text, Size size = Size::Body);
void Center(int width, float y, const std::string& text, Size size = Size::Body);
}
