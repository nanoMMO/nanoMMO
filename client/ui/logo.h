#ifndef NANOMMO_CLIENT_UI_LOGO_H_
#define NANOMMO_CLIENT_UI_LOGO_H_

#include <imgui.h>

namespace nanommo {

float LogoHeight(float width);

/// With its edge past the width. Without the picture, the name as text.
void DrawLogo(ImDrawList* draw, ImVec2 middle, float width, float alpha = 1.0f);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_LOGO_H_
