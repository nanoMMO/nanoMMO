#ifndef NANOMMO_CLIENT_UI_THEME_H_
#define NANOMMO_CLIENT_UI_THEME_H_

#include <string>
#include <vector>

#include <imgui.h>

namespace nanommo {

/// nanoMMO's own colours, as its videos and its website have them: the near
/// black of a dying fire, its reds, its embers, gold for what's prized, and
/// the cream of old paper for words.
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
// A pin a mark in the chat puts on the map, and the mark's link, sky blue.
inline constexpr ImU32 kPin = IM_COL32(110, 190, 255, 255);
/// The trim round every panel: gold gone dark with age.
inline constexpr ImU32 kBrass = IM_COL32(138, 98, 38, 255);
inline constexpr ImU32 kPaper = IM_COL32(243, 233, 220, 255);
inline constexpr ImU32 kMuted = IM_COL32(181, 162, 151, 255);
inline constexpr ImU32 kFaint = IM_COL32(143, 123, 112, 255);
inline constexpr ImU32 kShadow = IM_COL32(0, 0, 0, 200);
inline constexpr ImU32 kHealth = IM_COL32(214, 52, 46, 255);
inline constexpr ImU32 kHealthDark = IM_COL32(110, 16, 22, 255);
inline constexpr ImU32 kGood = IM_COL32(126, 214, 112, 255);
}  // namespace colors

/// The same colour, with its alpha times the share.
ImU32 Faded(ImU32 color, float share);

/// The faces the interface is set in: a book face for what's read, its bold,
/// and a carved capital face for titles. Before they're loaded, as in tests,
/// each is ImGui's own.
struct Fonts {
  ImFont* text = nullptr;
  ImFont* bold = nullptr;
  ImFont* title = nullptr;
  /// Cinzel Decorative's black, for the proclamations.
  ImFont* proclamation = nullptr;
};
const Fonts& GetFonts();

/// Loads the faces from the folder, in ImGui's font loading, with Font
/// Awesome's icons merged into the text face after them.
void LoadFonts(const std::string& folder);

/// Where the client's fonts are, next to it.
std::string FontFolder();

/// In points, at a scale of one.
inline constexpr float kTextSize = 18.0f;

/// The interface scale for a screen this high against 1080 points, times the
/// player's own, twice as big on 4K with a floor for reading. Given pixels, as
/// on Android, it uses pixels_per_point, giving 1.97 at 1080 pixels and 2.625.
float InterfaceScale(float height, float player, float pixels_per_point = 1.0f);

/// The scale the theme was last applied at, which points in the interface's
/// layouts are multiplied by.
float UiScale();
inline float Ui(float points) { return points * UiScale(); }
inline ImVec2 Ui(ImVec2 points) { return {Ui(points.x), Ui(points.y)}; }

/// ImGui's style in our colours, with its sizes and its text at the scale.
void ApplyTheme(float scale);

/// A panel's shape: a rectangle with its corners cut off.
void PathPanel(ImDrawList* draw, ImVec2 min, ImVec2 max, float cut);

/// A panel, as the windows have, dark and a little warmer at the top, in a
/// shape with its corners cut, trimmed in brass with a thin light inside it.
void DrawPanel(ImDrawList* draw, ImVec2 min, ImVec2 max, float alpha = 0.96f);

/// A diamond, filled, with an outline.
void DrawDiamond(ImDrawList* draw, ImVec2 centre, float radius, ImU32 fill,
                 ImU32 outline);

/// A line that fades in from its ends, under a title.
void DrawDivider(ImDrawList* draw, ImVec2 left, float width);

/// Text with a shadow under it.
void DrawShadowedText(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                      ImU32 color, const char* text);

/// Text that goes from one colour at its top to another at its bottom, with
/// a shadow, as titles have in gold.
void DrawGradientText(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                      ImU32 top, ImU32 bottom, const char* text);

/// A title in carved gold capitals, centred on the point at its top.
void DrawTitle(ImDrawList* draw, ImVec2 top_centre, float size,
               const char* text);

/// The part of an ImGui label that's shown: what's before any "##".
std::string Shown(const char* label);

/// The size of the close button in a panel's top right corner, which stands
/// Ui(8) down from the panel's top.
float CloseSize();

/// Begins a window drawn as one of our panels, with its title at the top, in
/// the player's language, and a close button that sets open to false, if open
/// isn't null. Always call EndPanel after it, as ImGui's End.
bool BeginPanel(const char* name, bool* open, ImGuiWindowFlags flags = 0,
                float alpha = 0.96f);
void EndPanel();

/// How far the windows the player leaves alone fade, as the share of how
/// they're drawn that they keep: 1 for not at all, as on the login screens.
/// Set once a frame, before the windows are built.
void SetFaded(float share);

/// Fades the window being built, with the windows inside it, once the player
/// has left it alone for `kLeftAlone` seconds, over `kFading` seconds, and
/// brings it back at once when the mouse comes over it or something in it is
/// in use, such as a field being typed in. Call it last, before ImGui's End,
/// as EndPanel does.
void FadeWhenLeftAlone();
inline constexpr double kLeftAlone = 3.0;
inline constexpr double kFading = 0.6;
/// The share of how they're drawn that the windows of the world keep, left
/// alone.
inline constexpr float kFaded = 0.5f;

/// How much of a window shows, from the share it fades to, `seconds` after
/// the player last had it under the mouse or in use.
float Showing(double seconds, float faded);

/// Where a button's label goes, and the colour to write it in.
struct ButtonFace {
  ImVec2 min;
  ImVec2 max;
  ImU32 ink;
};

/// How far a button's shadow shows below its face, which the face sinks by
/// while it's held, by the button's height.
float ButtonShadow(float height);

/// A button face in the panels' shape, with its corners cut, darkening towards
/// the bottom inside a brass rim, on a soft shadow. Gold when lit, otherwise
/// dark wine, brighter on hover, with a line of light along its top, sunk with
/// its light turned round while held, and grey with faint words while
/// disabled. Returns the face, for its label.
ButtonFace DrawButtonFace(ImDrawList* draw, ImVec2 min, ImVec2 max, bool lit,
                          bool hovered, bool held, bool enabled = true);

/// In points, how tall each button is, whatever its words.
inline constexpr float kButtonHeight = 42.0f;

/// A DrawButtonFace button kButtonHeight tall, gold for a screen's main
/// action, its label translated and shrunk to one line. True when clicked.
/// Width 0 fits the label, and below 0 takes the rest of the line.
bool GameButton(const char* label, float width = 0.0f, bool primary = false,
                bool enabled = true);

/// A bar that's full by the share, in its colour, in a dark trough with brass
/// round it and its words in the middle.
void DrawBar(ImDrawList* draw, ImVec2 min, ImVec2 max, float share, ImU32 color,
             ImU32 dark, const char* text);

/// A slot, as the bag's and the hotbar's are: a dark well in brass, which a
/// colour lights round its edge, such as gold while the mouse is over it, or
/// green or red while something dragged over it would go there or not.
void DrawSlot(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 edge);

/// A field's well, as the login's are, in a shape with its corners cut,
/// darker at the top, trimmed in brass that turns gold while it's typed in,
/// with a warm light from its floor, or a darker gold under the mouse.
void DrawWell(ImDrawList* draw, ImVec2 min, ImVec2 max, bool active,
              bool hovered);

/// A row in a list down the left of a window, as the settings' and the help's
/// pages and the quests are, the width of its column. Picked, it glows crimson
/// from a gold edge, its words in light gold. The icon, which can be null, goes
/// in a column of its own before the words, which are in carved capitals, or in
/// the book face when carved is false, as long names read better. A colour with
/// alpha in ink writes them in it while they aren't picked. True when clicked.
bool SideTab(const char* id, const char* icon, const char* text, bool picked,
             ImU32 ink = 0, bool carved = true);

/// An upright line that fades in from its ends, between a window's list on the
/// left and what it shows, height tall from top.
void DrawUpright(ImDrawList* draw, ImVec2 top, float height);

/// A slider as wide as what it's in, under its label on the left and its
/// value on the right, in the format, which a printf takes the value by: a
/// thin line of brass, gold up to the value, with a diamond on it to drag or
/// to click to, from lowest to highest. True when the value changed. The line
/// is the last item, for ImGui::IsItemDeactivatedAfterEdit.
bool GameSlider(const char* label, int* value, int lowest, int highest,
                const char* format);

/// A tooltip, as an item's or a skill's, with its picture over it when it has
/// one (a render texture, drawn the right way up), its title in carved gold
/// and its lines under it, each in the middle.
void CentredTooltip(const std::string& title,
                    const std::vector<std::string>& lines,
                    ImTextureID picture = 0, float picture_size = 0.0f);

/// A square button with an icon, as the chat's in the bottom left and the
/// windows' in the bottom right are, drawn by DrawButtonFace in the square the
/// radius reaches, red, lit while what it opens is open.
void DrawIconButton(ImDrawList* draw, ImVec2 centre, float radius,
                    const char* icon, bool hovered, bool on = false);

/// An icon in the middle of a slot, in its colour, on a glow of that colour.
void DrawSlotIcon(ImDrawList* draw, ImVec2 min, ImVec2 max, const char* icon,
                  ImU32 color, float alpha = 1.0f);

/// What the player's dragging, under the mouse, over everything else: its
/// icon in a slot of the size, where the mouse took hold of it.
void DrawDragged(const char* icon, ImU32 color, float size, ImVec2 grab);

/// The screens before the world and the loading screen, the dark of a fire
/// gone low with embers rising through it, as much of it as alpha says. Time
/// is in seconds, which the embers rise by.
void DrawBackdrop(ImDrawList* draw, ImVec2 size, float time,
                  float alpha = 1.0f);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_THEME_H_
