#ifndef NANOMMO_CLIENT_UI_LOOKS_DARK_H_
#define NANOMMO_CLIENT_UI_LOOKS_DARK_H_

#include <cstdint>
#include <string>
#include <string_view>

#include <imgui.h>

namespace nanommo::looks {

/// The ink and the bone of what stays as it's drawn, which Reink tells from
/// carve.h's by their last step of blue.
inline constexpr ImU32 kSoot = IM_COL32(22, 17, 15, 255);
inline constexpr ImU32 kPeat = IM_COL32(46, 37, 31, 255);
inline constexpr ImU32 kDust = IM_COL32(138, 119, 98, 255);
inline constexpr ImU32 kAsh = IM_COL32(194, 176, 146, 255);
inline constexpr ImU32 kChalk = IM_COL32(236, 224, 199, 255);
inline constexpr ImU32 kVermilion = IM_COL32(214, 72, 44, 255);

/// A straight line, sharp at each scale.
void Hairline(ImDrawList* draw, ImVec2 from, ImVec2 to, ImU32 color,
              float wide = 1.0f);

/// How much is left, as a line on a fainter one. Over the world it has a dark
/// edge.
void Level(ImDrawList* draw, ImVec2 min, ImVec2 max, float share, ImU32 color,
           bool shaded = false);

/// Letters with a soft dark round them, to read over the world.
void WriteOver(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
               ImU32 color, const std::string& text);

/// The hand-cut drawing in one color, with the same dark round it.
void CutOver(ImDrawList* draw, std::string_view icon, ImVec2 centre, float size,
             ImU32 color, ImU32 other);

/// A font's icon with the same dark round it, as large as a hand-cut one.
void GlyphOver(ImDrawList* draw, uint32_t code, ImVec2 centre, float size,
               ImU32 color);

/// A soft dark over the world, for what's written on it to read. It's deepest
/// at the anchor, a share of the box, and runs out before the box does.
void Dusk(ImVec2 min, ImVec2 max, ImVec2 anchor, float strength);

/// Goes over what was drawn since a vertex.
void FadeSince(ImDrawList* draw, int vertex, float alpha);

/// Returns how tall it came out.
float Say(ImDrawList* draw, ImFont* font, float size, ImVec2 at, ImU32 color,
          const std::string& text, float wrap = 0.0f);

/// The same, ending at a right edge.
void SayRight(ImDrawList* draw, ImFont* font, float size, ImVec2 top_right,
              ImU32 color, const std::string& text);

/// A row to click in a list, with a nick at its left while it's picked.
struct PageRow {
  bool clicked = false;
  bool hovered = false;
};
PageRow Row(const char* id, ImVec2 at, ImVec2 size, bool picked);

/// A nick a knife leaves, thick where it goes in.
void DrawNick(ImDrawList* draw, ImVec2 left_middle, float tall);

/// The cut under the tab in front, as far as it has come.
void DrawTabCut(ImDrawList* draw, ImVec2 left, float wide, float share,
                uint32_t seed);

/// Follows a share down, some way behind it. Needs a window for its state.
float Trailing(const char* id, float share);

/// Tells what's going on this frame, for the HUD to show less when it's quiet.
void Stir(bool busy, float seconds);
/// From 0 when it's quiet to 1.
float Stirred();

/// Fades what a scrolled window has at its top edge out, which would otherwise
/// be cut across. Call it last, before ImGui's EndChild.
void FadeTopEdge();

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_DARK_H_
