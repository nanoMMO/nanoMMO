#ifndef NANOMMO_CLIENT_UI_GILDED_H_
#define NANOMMO_CLIENT_UI_GILDED_H_

#include <string>

#include <imgui.h>

/// Lettering of the loading screen and the logo. The interface is in theme.h.
namespace nanommo::gilded {

struct Fonts {
  ImFont* text = nullptr;
  ImFont* title = nullptr;
};
const Fonts& GetFonts();

void LoadFonts(const std::string& folder);

void DrawShadowedText(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                      ImU32 color, const char* text);

void DrawGradientText(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                      ImU32 top, ImU32 bottom, const char* text);

void DrawTitle(ImDrawList* draw, ImVec2 top_centre, float size,
               const char* text);

void DrawBackdrop(ImDrawList* draw, ImVec2 size, float time,
                  float alpha = 1.0f);

}  // namespace nanommo::gilded

#endif  // NANOMMO_CLIENT_UI_GILDED_H_
