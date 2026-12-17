#include "client/ui/gui.h"

#include <imgui.h>
#include <raylib.h>
#include <rlImGui.h>

#include "client/platform/device.h"
#include "client/platform/input.h"
#include "client/platform/touch.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// Where the mouse goes once a finger has lifted, as far off the screen as
// raylib takes it.
constexpr int kOffScreen = -100000;

}  // namespace

Gui::Gui() {
  // raylib already scales for high-DPI screens, so the fonts need no scaling
  // for them. Our scale is for the screen's size.
  rlImGuiSetLoadFontsCallback([] { LoadFonts(FontFolder()); });
  rlImGuiSetup(true);
  ImGui::GetIO().IniFilename = nullptr;
  ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  // The cursor is ours, as the world has cursors of its own (see cursor.h).
  ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
}

Gui::~Gui() { rlImGuiShutdown(); }

void Gui::Begin(float player_scale) {
  // In points, as ImGui lays out in, so a Retina screen counts as half its
  // pixels.
  const float scale = InterfaceScale(static_cast<float>(GetScreenHeight()),
                                     player_scale, PixelsPerPoint());
  if (scale != applied_) {
    ApplyTheme(scale);
    applied_ = scale;
  }
  if (TouchScreen()) {
    Touch(TouchFingers());
  }
  rlImGuiBegin();
}

void Gui::Touch(const Fingers& fingers) {
  ImGuiIO& io = ImGui::GetIO();
  // A finger has no hover before it presses, and it wobbles, so a drag starts
  // further on, and a double tap can land further from the first.
  io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
  io.ConfigFlags |= ImGuiConfigFlags_IsTouchScreen;
  io.MouseDragThreshold = kStill * PixelsPerPoint();
  io.MouseDoubleClickMaxDist = 2.0f * kStill * PixelsPerPoint();
  io.MouseDoubleClickTime = 0.4f;
  // A long press is the right button, which opens an item's menu in the bag.
  if (fingers.long_press()) {
    io.AddMouseButtonEvent(ImGuiMouseButton_Right, true);
    io.AddMouseButtonEvent(ImGuiMouseButton_Right, false);
  }
  // The mouse stays where the last finger lifted, so once the GUI has had the
  // lift, it goes off the screen, and no tooltip stays up.
  if (lifted_ && fingers.down().empty()) {
    SetMousePosition(kOffScreen, kOffScreen);
  }
  lifted_ = fingers.lifted();
}

void Gui::End(bool shown) {
  if (shown) {
    rlImGuiEnd();
  } else {
    ImGui::Render();
  }
}

}  // namespace nanommo
