#ifndef NANOMMO_CLIENT_UI_GILDED_H_
#define NANOMMO_CLIENT_UI_GILDED_H_

#include <string>

#include <imgui.h>

/// Theme of the login and loading screens. The in-game theme is in theme.h.
namespace nanommo::gilded {

struct Fonts {
  ImFont* text = nullptr;
  ImFont* title = nullptr;
};
const Fonts& GetFonts();

/// Called by LoadFonts() in theme.h.
void LoadFonts(const std::string& folder);

/// RAII scope that applies this theme's style and font to ImGui.
class Dressed {
 public:
  Dressed();
  Dressed(const Dressed&) = delete;
  Dressed& operator=(const Dressed&) = delete;
  ~Dressed();

 private:
  ImGuiStyle before_;
};

void PathPanel(ImDrawList* draw, ImVec2 min, ImVec2 max, float cut);

void DrawDivider(ImDrawList* draw, ImVec2 left, float width);

void DrawShadowedText(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                      ImU32 color, const char* text);

void DrawGradientText(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                      ImU32 top, ImU32 bottom, const char* text);

void DrawTitle(ImDrawList* draw, ImVec2 top_centre, float size,
               const char* text);

/// EndPanel() must always follow, like ImGui::End().
void BeginPanel(const char* name, ImGuiWindowFlags flags);
void EndPanel();

/// Offset of a pressed button's face, by the button height.
float ButtonShadow(float height);

/// width 0 fits the label, below 0 fills the rest of the line.
bool GameButton(const char* label, float width = 0.0f, bool primary = false,
                bool enabled = true,
                ImGuiButtonFlags flags = ImGuiButtonFlags_None);

/// Background of a text field. lit is its highlight, [0, 1].
void DrawWell(ImDrawList* draw, ImVec2 min, ImVec2 max, float lit);

/// Animated background with rising embers. time in seconds.
void DrawBackdrop(ImDrawList* draw, ImVec2 size, float time,
                  float alpha = 1.0f);

}  // namespace nanommo::gilded

#endif  // NANOMMO_CLIENT_UI_GILDED_H_
