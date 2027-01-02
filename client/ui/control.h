#ifndef NANOMMO_CLIENT_UI_CONTROL_H_
#define NANOMMO_CLIENT_UI_CONTROL_H_

#include <imgui.h>

namespace nanommo {

/// ```
///   world --Tab, with a window in front--> focus on a Control()
///     ^                                      Tab, arrows   to the next
///     |                                      Enter, Space  presses it
///     +------- a click, or Escape -----------left, right   Nudged()
/// ```
///
/// While Navigating(), KeyPressed() and KeyHeld() leave the arrows and Space
/// to the window.

/// An invisible button that takes the focus, with an outline around it.
bool Control(const char* id, ImVec2 size);

/// Way that the arrows move the value of the last item, -1, 0 or 1. The focus
/// can't leave such an item to the left or the right.
int Nudged();

/// A window has the focus of ImGui, and Tab goes to the controls.
bool WindowTakesTab();

/// Call before ImGui::End() of a window with columns. ImGui moves left and
/// right to a control whose row overlaps, and this one takes the nearest row
/// if none does.
void CrossColumns();

/// Call once per frame. ImGui starts to move the focus with the first arrow
/// otherwise, which turns the camera or the tabs of the menu at that time.
void KeepArrowsForTheWorld();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_CONTROL_H_
