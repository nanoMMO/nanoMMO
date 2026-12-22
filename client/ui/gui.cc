#include "client/ui/gui.h"

#include <imgui.h>
#include <raylib.h>
#include <rlImGui.h>

#include "client/platform/device.h"
#include "client/platform/input.h"
#include "client/platform/touch.h"
#include "client/ui/looks/look.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// Where the mouse goes once a finger lifts, as far off as raylib takes it.
constexpr int kOffScreen = -100000;

}  // namespace

Gui::Gui() {
  // raylib already scales for high-DPI screens.
  rlImGuiSetLoadFontsCallback([] { LoadFonts(FontFolder()); });
  rlImGuiSetup(true);
  ShareIcons();
  ImGui::GetIO().IniFilename = nullptr;
  ImGui::GetIO().BackendFlags |= GuiRenderer::kBackendFlags;
  renderer_.emplace();
  ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
}

Gui::~Gui() {
  renderer_.reset();
  rlImGuiShutdown();
}

void Gui::Begin(float player_scale, UiLook look) {
  // In points, as ImGui lays out, which halves a Retina screen's pixels.
  const float scale = InterfaceScale(static_cast<float>(GetScreenHeight()),
                                     player_scale, PixelsPerPoint());
  if (scale != applied_ || look != looks::Current()) {
    looks::Use(look);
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
  // A finger wobbles further than a mouse.
  io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
  io.ConfigFlags |= ImGuiConfigFlags_IsTouchScreen;
  io.MouseDragThreshold = kStill * PixelsPerPoint();
  io.MouseDoubleClickMaxDist = 2.0f * kStill * PixelsPerPoint();
  io.MouseDoubleClickTime = 0.4f;
  if (fingers.long_press()) {
    io.AddMouseButtonEvent(ImGuiMouseButton_Right, true);
    io.AddMouseButtonEvent(ImGuiMouseButton_Right, false);
  }
  // The GUI has had the lift, and off the screen the mouse holds no tooltip up.
  if (lifted_ && fingers.down().empty()) {
    SetMousePosition(kOffScreen, kOffScreen);
  }
  lifted_ = fingers.lifted();
}

void Gui::End(bool shown) {
  ImGui::Render();
  if (shown) {
    renderer_->Draw(*ImGui::GetDrawData());
  }
}

}  // namespace nanommo
