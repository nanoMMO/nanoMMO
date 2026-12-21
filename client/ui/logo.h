#ifndef NANOMMO_CLIENT_UI_LOGO_H_
#define NANOMMO_CLIENT_UI_LOGO_H_

#include <imgui.h>

namespace nanommo {

/// How tall the logo's letters are when they're so wide.
float LogoHeight(float width);

/// The game's logo, carved gold letters with embers in the last ones, from the
/// picture scripts/logo.py draws. The letters are so wide and centred on the
/// middle, with their glow reaching past them, and show as much as alpha says.
/// Where the picture can't be read, the name stands there as a panel's title
/// does.
void DrawLogo(ImDrawList* draw, ImVec2 middle, float width, float alpha = 1.0f);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_LOGO_H_
