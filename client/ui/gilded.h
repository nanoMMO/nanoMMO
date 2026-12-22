#ifndef NANOMMO_CLIENT_UI_GILDED_H_
#define NANOMMO_CLIENT_UI_GILDED_H_

#include <string>

#include <imgui.h>

/// Wine and gold, for the login and the loading screen. theme.h has the parts
/// of the interface in the world.
namespace nanommo::gilded {

struct Fonts {
  ImFont* text = nullptr;
  ImFont* title = nullptr;
};
const Fonts& GetFonts();

/// theme.h's LoadFonts calls it.
void LoadFonts(const std::string& folder);

/// ImGui's style and its font are these while it's there.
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

/// Always call EndPanel after it, as ImGui's End.
void BeginPanel(const char* name, ImGuiWindowFlags flags);
void EndPanel();

/// How far a button's face sinks while it's held, by its height.
float ButtonShadow(float height);

/// Width 0 fits the label, and below 0 takes the rest of the line.
bool GameButton(const char* label, float width = 0.0f, bool primary = false,
                bool enabled = true,
                ImGuiButtonFlags flags = ImGuiButtonFlags_None);

/// The well a text field is typed in, lit from 0 to 1.
void DrawWell(ImDrawList* draw, ImVec2 min, ImVec2 max, float lit);

/// Embers rising through the dark. Time is in seconds.
void DrawBackdrop(ImDrawList* draw, ImVec2 size, float time,
                  float alpha = 1.0f);

}  // namespace nanommo::gilded

#endif  // NANOMMO_CLIENT_UI_GILDED_H_
