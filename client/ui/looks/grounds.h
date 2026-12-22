#ifndef NANOMMO_CLIENT_UI_LOOKS_GROUNDS_H_
#define NANOMMO_CLIENT_UI_LOOKS_GROUNDS_H_

#include <imgui.h>

struct ImGuiWindow;

namespace nanommo::looks {

/// What a panel is drawn on.
enum class Ground {
  /// A sheet of paper with ink on it, for the bag and the tooltips.
  kPaper,
  /// A block of ink, for what's over the world all the time.
  kInk,
  /// The dark under the menu and the windows, whose words are cut out of it.
  kSlab,
};

/// ImGui's own colors on a ground.
void Dress(ImGuiStyle& style, Ground ground);

/// Gives a ground's inks to what a window drew in the colors of theme.h.
void Reink(ImGuiWindow* window, Ground ground);

/// Keeps the colors of what's drawn while it's there from Reink, for a sheet
/// of paper on a slab.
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

/// The ink for one of the game's colors, or the color as it is.
ImU32 InkFor(ImU32 color, Ground ground);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_GROUNDS_H_
