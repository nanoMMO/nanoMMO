#ifndef NANOMMO_CLIENT_UI_LOOKS_LOOK_H_
#define NANOMMO_CLIENT_UI_LOOKS_LOOK_H_

#include <imgui.h>

struct ImGuiWindow;

namespace nanommo {

/// How the interface is drawn, by settings.proto's Look.
enum class UiLook { kWineAndGold, kWoodcut, kModern };

namespace looks {

/// The look of this frame. The login's always kWineAndGold.
UiLook Current();
void Use(UiLook look);

inline bool Modern() { return Current() == UiLook::kModern; }
inline bool Woodcut() { return Current() == UiLook::kWoodcut; }
/// By the code in this folder, as all but the wine and gold are.
inline bool Drawn() { return Current() != UiLook::kWineAndGold; }

/// What a panel is drawn on.
enum class Ground {
  /// A sheet of paper with ink on it, for the windows. Dark in the modern one.
  kPaper,
  /// A block of ink, for what's over the world all the time.
  kInk,
};

/// ImGui's colors on a ground.
void Dress(ImGuiStyle& style, Ground ground);

/// Gives the look's colors to what a window drew in the game's own.
void Reink(ImGuiWindow* window, Ground ground);

/// The ink for one of the game's colors, or the color as it is.
ImU32 InkFor(ImU32 color, Ground ground);

}  // namespace looks
}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_LOOKS_LOOK_H_
