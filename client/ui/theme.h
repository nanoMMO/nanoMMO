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
inline constexpr ImU32 kHealthDark = IM_COL32(110, 16, 22, 255);
inline constexpr ImU32 kGood = IM_COL32(126, 214, 112, 255);
}  // namespace colors

ImU32 Faded(ImU32 color, float share);

/// From one to the other by a share, with the alpha of the first.
ImU32 Mixed(ImU32 from, ImU32 to, float share);

struct Fonts {
  ImFont* text = nullptr;
  ImFont* bold = nullptr;
  ImFont* title = nullptr;
  ImFont* proclamation = nullptr;
  /// For a page of reading.
  ImFont* read = nullptr;
  /// For what's counted, at a large size.
  ImFont* number = nullptr;
};
/// The current look's.
const Fonts& GetFonts();

/// Call it in ImGui's font loading.
void LoadFonts(const std::string& folder);
/// Gives each look the icons that rlImGui adds after LoadFonts.
void ShareIcons();

std::string FontFolder();

/// In points, at a scale of one.
inline constexpr float kTextSize = 18.0f;

/// One on a screen 1080 points high, times the player's own.
float InterfaceScale(float height, float player, float pixels_per_point = 1.0f);

/// What the points in the interface's layouts are multiplied by.
float UiScale();
inline float Ui(float points) { return points * UiScale(); }
inline ImVec2 Ui(ImVec2 points) { return {Ui(points.x), Ui(points.y)}; }

/// ImGui's style in our colors, with its sizes and text at the scale.
void ApplyTheme(float scale);

void PathPanel(ImDrawList* draw, ImVec2 min, ImVec2 max, float cut);

void DrawPanel(ImDrawList* draw, ImVec2 min, ImVec2 max, float alpha = 0.96f);

void DrawDiamond(ImDrawList* draw, ImVec2 centre, float radius, ImU32 fill,
                 ImU32 outline);

void DrawDivider(ImDrawList* draw, ImVec2 left, float width);

void DrawShadowedText(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                      ImU32 color, const char* text);

void DrawGradientText(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                      ImU32 top, ImU32 bottom, const char* text);

void DrawTitle(ImDrawList* draw, ImVec2 top_centre, float size,
               const char* text);

/// What's before the "##" of an ImGui label.
std::string Shown(const char* label);

float CloseSize();

/// Closing sets open to false. Always call EndPanel after it, as ImGui's End.
bool BeginPanel(const char* name, bool* open, ImGuiWindowFlags flags = 0,
                float alpha = 0.96f);
/// The same on a sheet of paper.
bool BeginSheet(const char* name, bool* open, ImGuiWindowFlags flags = 0);
void EndPanel();

/// The share of their alpha that windows left alone keep.
void SetFaded(float share);

/// Call it last, before ImGui's End.
void FadeWhenLeftAlone();
/// The share of its alpha that the window keeps. Call it as the one before.
void FadeWindow(float share);
inline constexpr double kLeftAlone = 3.0;
inline constexpr double kFading = 0.6;
inline constexpr float kFaded = 0.5f;

/// How much of a window shows, seconds after the player last used it.
float Showing(double seconds, float faded);

struct ButtonFace {
  ImVec2 min;
  ImVec2 max;
  ImU32 ink;
};

/// How far a button's face sinks while it's held, by its height.
float ButtonShadow(float height);

/// Gold when lit, otherwise dark wine. Returns the face, for its label.
ButtonFace DrawButtonFace(ImDrawList* draw, ImVec2 min, ImVec2 max, bool lit,
                          bool hovered, bool held, bool enabled = true);

/// In points.
inline constexpr float kButtonHeight = 42.0f;

/// Width 0 fits the label, and below 0 takes the rest of the line.
bool GameButton(const char* label, float width = 0.0f, bool primary = false,
                bool enabled = true,
                ImGuiButtonFlags flags = ImGuiButtonFlags_None);

void DrawBar(ImDrawList* draw, ImVec2 min, ImVec2 max, float share, ImU32 color,
             ImU32 dark, const char* text);

void DrawSlot(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 edge);

/// The well a text field is typed in, lit from 0 to 1.
void DrawWell(ImDrawList* draw, ImVec2 min, ImVec2 max, float lit);

/// A row in a window's list. The icon can be null.
bool SideTab(const char* id, const char* icon, const char* text, bool picked,
             ImU32 ink = 0, bool carved = true);

void DrawUpright(ImDrawList* draw, ImVec2 top, float height);

/// The format is printf's. The line is ImGui's last item.
bool GameSlider(const char* label, int* value, int lowest, int highest,
                const char* format);

void CentredTooltip(const std::string& title,
                    const std::vector<std::string>& lines,
                    ImTextureID picture = 0, float picture_size = 0.0f);

void DrawIconButton(ImDrawList* draw, ImVec2 centre, float radius,
                    const char* icon, bool hovered, bool on = false);

void DrawSlotIcon(ImDrawList* draw, ImVec2 min, ImVec2 max, const char* icon,
                  ImU32 color, float alpha = 1.0f);

void DrawDragged(const char* icon, ImU32 color, float size, ImVec2 grab);

/// Embers rising through the dark. Time is in seconds.
void DrawBackdrop(ImDrawList* draw, ImVec2 size, float time,
                  float alpha = 1.0f);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_THEME_H_
