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

/// wide is in points at scale 1.
void Hairline(ImDrawList* draw, ImVec2 from, ImVec2 to, ImU32 color,
              float wide = 1.0f);

/// shaded adds a dark border, for use over the world.
void Level(ImDrawList* draw, ImVec2 min, ImVec2 max, float share, ImU32 color,
           bool shaded = false);

/// Text with a soft shadow, for use over the world.
void WriteOver(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
               ImU32 color, const std::string& text);

void CutOver(ImDrawList* draw, std::string_view icon, ImVec2 centre, float size,
             ImU32 color, ImU32 other);

void GlyphOver(ImDrawList* draw, uint32_t code, ImVec2 centre, float size,
               ImU32 color);

/// Still smoke behind HUD text, which fades out within 24 points of the box.
void Dusk(ImVec2 min, ImVec2 max, float strength);

void FadeSince(ImDrawList* draw, int vertex, float alpha);

/// Returns the text height. wrap is the line width, 0 for no wrapping.
float Say(ImDrawList* draw, ImFont* font, float size, ImVec2 at, ImU32 color,
          const std::string& text, float wrap = 0.0f);

void SayRight(ImDrawList* draw, ImFont* font, float size, ImVec2 top_right,
              ImU32 color, const std::string& text);

struct PageRow {
  bool clicked = false;
  bool hovered = false;
};
PageRow Row(const char* id, ImVec2 at, ImVec2 size, bool picked);

void DrawNick(ImDrawList* draw, ImVec2 left_middle, float tall);

/// share is the progress of the animation.
void DrawTabCut(ImDrawList* draw, ImVec2 left, float wide, float share,
                uint32_t seed);

/// Follows share, with a delay when it falls. State is kept by ImGui id.
float Trailing(const char* id, float share);

/// Called once per frame. busy makes the HUD opaque, else it fades.
void Stir(bool busy, float seconds);
/// HUD activity, 0 when quiet to 1.
float Stirred();

/// Stands in for a scroll bar. Fades the content and draws an arrow at an edge
/// that has more beyond it. Call right before EndChild().
void ShowMore();

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_DARK_H_
