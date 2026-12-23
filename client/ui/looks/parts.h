#ifndef NANOMMO_CLIENT_UI_LOOKS_PARTS_H_
#define NANOMMO_CLIENT_UI_LOOKS_PARTS_H_

#include <string>

#include <imgui.h>

#include "client/ui/looks/grounds.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

/// Woodcut drawing for the widgets of theme.h, called by theme.cc.

/// Ground of the current panel, kInk outside a panel.
Ground GroundNow();

/// Pushes a ground and sets its ImGui style colors. LeaveGround() pops it.
void EnterGround(Ground ground);
void LeaveGround();

/// Scope for drawing on paper over another ground.
class OnSheet {
 public:
  explicit OnSheet(const ImDrawList* draw);
  OnSheet(const OnSheet&) = delete;
  OnSheet& operator=(const OnSheet&) = delete;
  ~OnSheet();

 private:
  AsDrawn drawn_;
};

/// True if text is light on the current ground.
inline bool Dark() { return GroundNow() != Ground::kPaper; }

struct PanelFace {
  ImVec2 min;
  ImVec2 max;
  std::string title;
  float alpha = 1.0f;
  bool resizes = false;
};

/// Window background and title. At alpha 0.5 and below, kInk has text alone,
/// and its title shows again at 0.
void DrawGround(ImDrawList* draw, const PanelFace& face, Ground ground);

void DrawCross(ImDrawList* draw, ImVec2 middle, float arm, bool hovered,
               bool shown);

ButtonFace DrawCutButton(ImDrawList* draw, ImVec2 min, ImVec2 max, bool lit,
                         bool hovered, bool held, bool enabled);

void DrawCutBar(ImDrawList* draw, ImVec2 min, ImVec2 max, float share,
                ImU32 color, const char* text);

/// lit in [0, 1].
void DrawCutWell(ImDrawList* draw, ImVec2 min, ImVec2 max, float lit);

/// With an outline over the world, plain on paper.
void DrawCutTitle(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                  ImU32 color, const char* text);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_PARTS_H_
