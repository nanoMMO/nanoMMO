#ifndef NANOMMO_CLIENT_UI_LOOKS_GROUNDS_H_
#define NANOMMO_CLIENT_UI_LOOKS_GROUNDS_H_

#include <imgui.h>

struct ImGuiWindow;

namespace nanommo::looks {

/// Background of a panel. BeginPanel() and EndPanel() of theme.cc set the
/// colors.
///
/// ```
///  BeginPanel()   EnterGround()   pushes the ground of the window
///       |         DrawGround()    background and title
///       v
///  widgets        draw with the colors of theme.h and carve.h
///       |         OnSheet marks vertices on paper, which Reink() skips
///       v
///  EndPanel()     Reink()         vertex color -> InkFor(color, ground)
///                 LeaveGround()   back to the enclosing ground
/// ```
enum class Ground {
  /// Paper with dark ink, for the prints of the maps. InkFor() keeps the
  /// colors.
  kPaper,
  /// Dark ink directly over the world, for the HUD.
  kInk,
  /// Dark page with light text, for the menu and windows.
  kSlab,
};

/// Sets the colors of ImGui's widgets.
void Dress(ImGuiStyle& style);

void Reink(ImGuiWindow* window, Ground ground);

/// Scope whose vertices Reink() skips, such as paper on a slab.
class AsDrawn {
 public:
  explicit AsDrawn(const ImDrawList* draw);
  AsDrawn(const AsDrawn&) = delete;
  AsDrawn& operator=(const AsDrawn&) = delete;
  ~AsDrawn();

 private:
  const ImDrawList* draw_;
  int first_;
};

/// Color to use on a ground. Unknown colors are returned unchanged.
ImU32 InkFor(ImU32 color, Ground ground);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_GROUNDS_H_
