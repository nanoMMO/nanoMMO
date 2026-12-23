#ifndef NANOMMO_CLIENT_UI_LOOKS_DARK_H_
#define NANOMMO_CLIENT_UI_LOOKS_DARK_H_

#include <cstdint>
#include <string>
#include <string_view>

#include <imgui.h>

namespace nanommo::looks {

/// Final colors, which Reink() leaves unchanged. The blue of kSoot and kChalk
/// is one step off kInk and kBone, to tell them apart.
inline constexpr ImU32 kSoot = IM_COL32(22, 17, 15, 255);
inline constexpr ImU32 kPeat = IM_COL32(46, 37, 31, 255);
inline constexpr ImU32 kDust = IM_COL32(138, 119, 98, 255);
inline constexpr ImU32 kAsh = IM_COL32(194, 176, 146, 255);
inline constexpr ImU32 kChalk = IM_COL32(236, 224, 199, 255);
inline constexpr ImU32 kVermilion = IM_COL32(214, 72, 44, 255);

/// Straight line on whole pixels. wide is in points at scale 1.
void Hairline(ImDrawList* draw, ImVec2 from, ImVec2 to, ImU32 color,
              float wide = 1.0f);

/// Flat bar on a faint background. shaded adds a dark
/// border, for use over the world.
void Level(ImDrawList* draw, ImVec2 min, ImVec2 max, float share, ImU32 color,
           bool shaded = false);

/// Text with a soft shadow, for use over the world.
void WriteOver(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
               ImU32 color, const std::string& text);

/// Icon of icons.cc in one color, with the same shadow.
void CutOver(ImDrawList* draw, std::string_view icon, ImVec2 centre, float size,
             ImU32 color, ImU32 other);

/// Font Awesome glyph with the same shadow, scaled to the size of an icon.
void GlyphOver(ImDrawList* draw, uint32_t code, ImVec2 centre, float size,
               ImU32 color);

/// Dark gradient behind HUD text. Darkest at anchor, a fraction of the box, and
/// transparent at the borders.
void Dusk(ImVec2 min, ImVec2 max, ImVec2 anchor, float strength);

/// Multiplies the alpha of all vertices added after index vertex.
void FadeSince(ImDrawList* draw, int vertex, float alpha);

/// Returns the text height. wrap is the line width, 0 for no wrapping.
float Say(ImDrawList* draw, ImFont* font, float size, ImVec2 at, ImU32 color,
          const std::string& text, float wrap = 0.0f);

/// Right-aligned at top_right.
void SayRight(ImDrawList* draw, ImFont* font, float size, ImVec2 top_right,
              ImU32 color, const std::string& text);

/// Clickable list row, with a mark on the left if picked.
struct PageRow {
  bool clicked = false;
  bool hovered = false;
};
PageRow Row(const char* id, ImVec2 at, ImVec2 size, bool picked);

/// Mark of the selected row.
void DrawNick(ImDrawList* draw, ImVec2 left_middle, float tall);

/// Underline of the selected tab. share is the progress of its animation.
void DrawTabCut(ImDrawList* draw, ImVec2 left, float wide, float share,
                uint32_t seed);

/// Follows share, with a delay when it falls. Keeps its state in
/// the current ImGui window.
float Trailing(const char* id, float share);

/// Called once per frame. busy makes the HUD opaque, and it fades
/// after some quiet seconds.
void Stir(bool busy, float seconds);
/// HUD activity, 0 when quiet to 1.
float Stirred();

/// Fades the top edge of scrolled content. Call right before EndChild().
void FadeTopEdge();

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_DARK_H_
