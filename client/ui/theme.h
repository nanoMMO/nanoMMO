#ifndef NANOMMO_CLIENT_UI_THEME_H_
#define NANOMMO_CLIENT_UI_THEME_H_

#include <string>
#include <vector>

#include <imgui.h>

namespace nanommo {

namespace colors {
inline constexpr ImU32 kNight = IM_COL32(11, 5, 7, 255);
inline constexpr ImU32 kCoal = IM_COL32(30, 14, 17, 255);
inline constexpr ImU32 kWine = IM_COL32(76, 11, 20, 255);
inline constexpr ImU32 kCrimson = IM_COL32(148, 18, 31, 255);
inline constexpr ImU32 kRed = IM_COL32(196, 29, 41, 255);
inline constexpr ImU32 kEmber = IM_COL32(255, 90, 60, 255);
inline constexpr ImU32 kFlame = IM_COL32(255, 160, 74, 255);
inline constexpr ImU32 kGold = IM_COL32(255, 211, 77, 255);
inline constexpr ImU32 kGoldLight = IM_COL32(255, 243, 196, 255);
inline constexpr ImU32 kGoldDark = IM_COL32(201, 138, 18, 255);
inline constexpr ImU32 kPin = IM_COL32(110, 190, 255, 255);
inline constexpr ImU32 kBrass = IM_COL32(138, 98, 38, 255);
inline constexpr ImU32 kPaper = IM_COL32(243, 233, 220, 255);
inline constexpr ImU32 kMuted = IM_COL32(181, 162, 151, 255);
inline constexpr ImU32 kFaint = IM_COL32(143, 123, 112, 255);
inline constexpr ImU32 kShadow = IM_COL32(0, 0, 0, 200);
inline constexpr ImU32 kHealth = IM_COL32(214, 52, 46, 255);
inline constexpr ImU32 kGood = IM_COL32(126, 214, 112, 255);
}  // namespace colors

ImU32 Faded(ImU32 color, float share);

/// Linear blend of the colors. Keeps the alpha of from.
ImU32 Mixed(ImU32 from, ImU32 to, float share);

struct Fonts {
  ImFont* text = nullptr;
  ImFont* bold = nullptr;
  ImFont* title = nullptr;
  ImFont* proclamation = nullptr;
  /// Digits at large sizes.
  ImFont* number = nullptr;
};
const Fonts& GetFonts();

/// Called from rlImGui's font callback, see Gui::Gui().
void LoadFonts(const std::string& folder);
/// Merges the icons that rlImGui adds after LoadFonts() into the other fonts.
void ShareIcons();
/// Falls back to others for missing glyphs, and to ImGui's default font
/// if the file can't be read.
ImFont* LoadFont(const std::string& folder, const char* file,
                 const char* others = nullptr);

std::string FontFolder();

/// Points at scale 1.
inline constexpr float kTextSize = 18.0f;

/// 1 on a screen 1080 points high, times the player's setting.
float InterfaceScale(float height, float player, float pixels_per_point = 1.0f);

/// Current interface scale.
float UiScale();
inline float Ui(float points) { return points * UiScale(); }
inline ImVec2 Ui(ImVec2 points) { return {Ui(points.x), Ui(points.y)}; }

/// Sets ImGui's colors, sizes and font size for the scale.
void ApplyTheme(float scale);

void DrawPanel(ImDrawList* draw, ImVec2 min, ImVec2 max, float alpha = 0.96f);

void DrawDiamond(ImDrawList* draw, ImVec2 centre, float radius, ImU32 fill,
                 ImU32 outline);

void DrawShadowedText(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                      ImU32 color, const char* text);

void DrawGradientText(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                      ImU32 top, ImU32 bottom, const char* text);

void DrawTitle(ImDrawList* draw, ImVec2 top_centre, float size,
               const char* text);

/// The visible part of an ImGui label, before "##".
std::string Shown(const char* label);

float CloseSize();

/// The close button sets *open to false. EndPanel() must always
/// follow, like ImGui::End().
bool BeginPanel(const char* name, bool* open, ImGuiWindowFlags flags = 0,
                float alpha = 0.96f);
/// BeginPanel with a paper background.
bool BeginSheet(const char* name, bool* open, ImGuiWindowFlags flags = 0);
void EndPanel(bool fades = true);

/// Alpha of idle windows, [0, 1].
void SetFaded(float share);

/// Fades an idle window. Call it right before ImGui::End().
void FadeWhenLeftAlone();
/// Multiplies the alpha of the current window. Call it
/// right before ImGui::End().
void FadeWindow(float share);
inline constexpr double kLeftAlone = 3.0;
inline constexpr double kFading = 0.6;
inline constexpr float kFaded = 0.5f;

/// Alpha of a window left idle for seconds.
float Showing(double seconds, float faded);

struct ButtonFace {
  ImVec2 min;
  ImVec2 max;
  ImU32 ink;
};

/// Points.
inline constexpr float kButtonHeight = 42.0f;

/// width 0 fits the label, below 0 fills the rest of the line.
bool GameButton(const char* label, float width = 0.0f, bool primary = false,
                bool enabled = true,
                ImGuiButtonFlags flags = ImGuiButtonFlags_None);

void DrawBar(ImDrawList* draw, ImVec2 min, ImVec2 max, float share, ImU32 color,
             ImU32 dark, const char* text);

/// Background of a text field. lit is its highlight, [0, 1].
void DrawWell(ImDrawList* draw, ImVec2 min, ImVec2 max, float lit);

/// One or two lines at the mouse.
void Tooltip(const std::string& text);
void CentredTooltip(const std::string& title,
                    const std::vector<std::string>& lines,
                    ImTextureID picture = 0, float picture_size = 0.0f);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_THEME_H_
