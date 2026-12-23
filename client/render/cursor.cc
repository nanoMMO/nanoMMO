#include "client/render/cursor.h"

#include <imgui.h>
#include <raylib.h>

#include "client/platform/device.h"

namespace nanommo {

namespace {

int GuiCursor() {
  switch (ImGui::GetMouseCursor()) {
    case ImGuiMouseCursor_TextInput:
      return MOUSE_CURSOR_IBEAM;
    case ImGuiMouseCursor_Hand:
      return MOUSE_CURSOR_POINTING_HAND;
    case ImGuiMouseCursor_ResizeAll:
      return MOUSE_CURSOR_RESIZE_ALL;
    case ImGuiMouseCursor_ResizeEW:
      return MOUSE_CURSOR_RESIZE_EW;
    case ImGuiMouseCursor_ResizeNS:
      return MOUSE_CURSOR_RESIZE_NS;
    case ImGuiMouseCursor_ResizeNESW:
      return MOUSE_CURSOR_RESIZE_NESW;
    case ImGuiMouseCursor_ResizeNWSE:
      return MOUSE_CURSOR_RESIZE_NWSE;
    case ImGuiMouseCursor_NotAllowed:
      return MOUSE_CURSOR_NOT_ALLOWED;
    default:
      return MOUSE_CURSOR_DEFAULT;
  }
}

}  // namespace

void UpdateCursor(Pointing pointing) {
  if (TouchScreen()) {
    return;
  }
  int cursor = MOUSE_CURSOR_DEFAULT;
  if (ImGui::GetIO().WantCaptureMouse) {
    cursor = GuiCursor();
  } else if (pointing == Pointing::kNpc || pointing == Pointing::kItem ||
             pointing == Pointing::kGate || pointing == Pointing::kTerminal) {
    cursor = MOUSE_CURSOR_POINTING_HAND;
  } else if (pointing == Pointing::kMonster) {
    cursor = MOUSE_CURSOR_CROSSHAIR;
  }
  // Skip redundant calls, since each one goes to the window system.
  static int shown = -1;
  if (cursor != shown) {
    SetMouseCursor(cursor);
    shown = cursor;
  }
}

}  // namespace nanommo
