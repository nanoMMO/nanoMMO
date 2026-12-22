#ifndef NANOMMO_CLIENT_UI_LOOKS_WOODCUT_H_
#define NANOMMO_CLIENT_UI_LOOKS_WOODCUT_H_

#include <string>

#include <imgui.h>

#include "client/ui/looks/look.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

/// The theme's parts, as a woodcut has them. theme.cc calls these.

/// The ground of the panel being built, or ink outside one.
Ground GroundNow();

/// Swaps ImGui's colors for the ground's until LeaveGround.
void EnterGround(Ground ground);
void LeaveGround();

/// A sheet of paper on a slab or over the world, while it's there.
class OnSheet {
 public:
  explicit OnSheet(const ImDrawList* draw);
  OnSheet(const OnSheet&) = delete;
  OnSheet& operator=(const OnSheet&) = delete;
  ~OnSheet();

 private:
  AsDrawn drawn_;
};

/// Words are light on it.
inline bool Dark() { return Modern() && GroundNow() != Ground::kPaper; }

struct PanelFace {
  ImVec2 min;
  ImVec2 max;
  std::string title;
  float alpha = 1.0f;
  bool resizes = false;
};

/// Under a window's own drawing. Below half its alpha, ink shows its words
/// alone, and at 0 its title too.
void DrawGround(ImDrawList* draw, const PanelFace& face, Ground ground);

void DrawCross(ImDrawList* draw, ImVec2 middle, float arm, bool hovered,
               bool shown);

ButtonFace DrawCutButton(ImDrawList* draw, ImVec2 min, ImVec2 max, bool lit,
                         bool hovered, bool held, bool enabled);

void DrawCutBar(ImDrawList* draw, ImVec2 min, ImVec2 max, float share,
                ImU32 color, const char* text);

void DrawCutSlot(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 edge);

void DrawCutGlyph(ImDrawList* draw, ImVec2 min, ImVec2 max, const char* icon,
                  ImU32 color, float alpha);

/// Lit from 0 to 1.
void DrawCutWell(ImDrawList* draw, ImVec2 min, ImVec2 max, float lit);

void DrawCutTab(ImDrawList* draw, ImVec2 min, ImVec2 max, const char* icon,
                const char* text, bool picked, bool hovered, bool carved,
                ImU32 ink);

void DrawCutSlider(ImDrawList* draw, ImVec2 from, ImVec2 to, float share,
                   bool held);

void DrawCutIconButton(ImDrawList* draw, ImVec2 centre, float radius,
                       const char* icon, bool hovered, bool on);

/// On its own over the world, cut out of ink, or in ink on a sheet.
void DrawCutTitle(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                  ImU32 color, const char* text);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_WOODCUT_H_
