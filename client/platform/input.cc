#include "client/platform/input.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "client/platform/device.h"
#include "client/platform/text_field.h"
#include "client/platform/touch.h"

namespace nanommo {

namespace {

constexpr float kTurnSpeed = std::numbers::pi_v<float>;

// Radians per point dragged.
constexpr float kDragTurn = 0.005f;

// Fraction of the distance per notch.
constexpr float kZoomStep = 0.1f;

struct MovementKey {
  int key = 0;
  int arrow = 0;
  float x = 0.0f;
  float z = 0.0f;
};

constexpr std::array<MovementKey, DoubleTap::kKeys> kMovement{{
    {.key = KEY_W, .arrow = KEY_UP, .z = -1.0f},
    {.key = KEY_S, .arrow = KEY_DOWN, .z = 1.0f},
    {.key = KEY_A, .arrow = KEY_LEFT, .x = -1.0f},
    {.key = KEY_D, .arrow = KEY_RIGHT, .x = 1.0f},
}};

int KeyOf(int slot) { return slot == 9 ? KEY_ZERO : KEY_ONE + slot; }

// Not NoInputs, a mask that includes the NoNav flags the HUD windows set.
std::vector<Box> Windows() {
  std::vector<Box> windows;
  for (const ImGuiWindow* window : ImGui::GetCurrentContext()->Windows) {
    if (window->Active && !window->Hidden &&
        (window->Flags & ImGuiWindowFlags_NoMouseInputs) == 0) {
      windows.push_back({.min = {window->Pos.x, window->Pos.y},
                         .max = {window->Pos.x + window->Size.x,
                                 window->Pos.y + window->Size.y}});
    }
  }
  return windows;
}

}  // namespace

bool Writing() {
  return ImGui::GetIO().WantTextInput || PageFields().editing().has_value();
}

std::optional<int> PressedHotbarKey() {
  const bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
  for (int slot = 0; slot < kHotbarKeys; ++slot) {
    if (IsKeyPressed(KeyOf(slot))) {
      return shift ? slot + kHotbarKeys : slot;
    }
  }
  return std::nullopt;
}

Vector3 MovementOf(int key) {
  const MovementKey& of = kMovement[static_cast<std::size_t>(key)];
  return {of.x, 0.0f, of.z};
}

bool ClickHeld() {
  return !TouchScreen() && !ImGui::GetIO().WantCaptureMouse &&
         IsMouseButtonDown(MOUSE_BUTTON_LEFT);
}

#ifdef __EMSCRIPTEN__
Input::Input()
    : listening_(
          emscripten_set_wheel_callback("#canvas", this, false, OnWheel) ==
          EMSCRIPTEN_RESULT_SUCCESS) {}

Input::~Input() {
  emscripten_set_wheel_callback("#canvas", nullptr, false, nullptr);
}

bool Input::OnWheel(int /*type*/, const EmscriptenWheelEvent* event,
                    void* input) {
  float& turned = static_cast<Input*>(input)->turned_;
  // One notch is about 100 pixels or three lines. deltaY is positive downward.
  switch (event->deltaMode) {
    case DOM_DELTA_PIXEL:
      turned -= static_cast<float>(event->deltaY) / 100.0f;
      break;
    case DOM_DELTA_LINE:
      turned -= static_cast<float>(event->deltaY) / 3.0f;
      break;
    default:
      turned -= static_cast<float>(event->deltaY);
      break;
  }
  return true;
}
#else
Input::Input() = default;
Input::~Input() = default;
#endif

void Input::Read(const TouchControls& controls) {
#ifdef __ANDROID__
  if (keyboard_.TakeCancelled()) {
    fingers_.Cancel();
  }
#endif
  std::vector<TouchPoint> points;
  if (TouchScreen()) {
    for (int i = 0; i < GetTouchPointCount(); ++i) {
      points.push_back({.id = GetTouchPointId(i), .at = GetTouchPosition(i)});
    }
  }
  fingers_.Update(points,
                  {.windows = Windows(),
                   .buttons = controls.Buttons(),
                   .stick = controls.stick,
                   .pixels_per_point = controls.pixels_per_point},
                  GetFrameTime());
#ifdef __EMSCRIPTEN__
  if (listening_) {
    wheel_ = std::exchange(turned_, 0.0f);
    return;
  }
#endif
  wheel_ = GetMouseWheelMove();
}

bool Input::EscapePressed() {
#ifdef __ANDROID__
  if (keyboard_.TakeBack()) {
    return true;
  }
#endif
  return IsKeyPressed(KEY_ESCAPE);
}

std::array<bool, DoubleTap::kKeys> Input::MovementKeys() const {
  std::array<bool, DoubleTap::kKeys> down{};
  if (!Typing()) {
    std::ranges::transform(kMovement, down.begin(), [](const MovementKey& of) {
      return IsKeyDown(of.key) || IsKeyDown(of.arrow);
    });
  }
  return down;
}

Vector3 Input::Movement() const {
  Vector3 direction{0.0f, 0.0f, 0.0f};
  if (const Finger* thumb = fingers_.Owned(Owner::kStick)) {
    direction = StickMovement(thumb->landed, thumb->at, PixelsPerPoint());
  }
  const std::array<bool, DoubleTap::kKeys> down = MovementKeys();
  for (std::size_t key = 0; key < down.size(); ++key) {
    if (down[key]) {
      direction.x += kMovement[key].x;
      direction.z += kMovement[key].z;
    }
  }
  return direction;
}

bool Input::Running() const {
  if (const Finger* thumb = fingers_.Owned(Owner::kStick);
      thumb != nullptr &&
      StickRunning(thumb->landed, thumb->at, PixelsPerPoint())) {
    return true;
  }
  return !Typing() && (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT));
}

bool Input::AttackDiscHeld() const { return fingers_.Held(kAttackButton); }

bool Input::Jumping() const {
  return fingers_.Held(kJumpButton) || (!Typing() && IsKeyDown(KEY_SPACE));
}

bool Input::Dashing() const {
  return fingers_.Held(kDashButton) || (!Typing() && IsKeyDown(KEY_V));
}

float Input::Rising() const {
  return (Jumping() ? 1.0f : 0.0f) - (Dashing() ? 1.0f : 0.0f);
}

std::optional<int> Input::HotbarKey() const {
  return Typing() ? std::nullopt : PressedHotbarKey();
}

bool Input::HotbarKeyHeld(int slot) const {
  return !Typing() && IsKeyDown(KeyOf(slot % kHotbarKeys));
}

bool Input::ClickedWorld() const {
  if (TouchScreen()) {
    return fingers_.tap().has_value();
  }
  return !ImGui::GetIO().WantCaptureMouse &&
         IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

std::optional<Vector2> Input::PointerPosition() const {
  if (TouchScreen()) {
    if (const std::optional<Vector2> tapped = fingers_.tap()) {
      return tapped;
    }
    if (const Finger* finger = fingers_.Owned(Owner::kWorld)) {
      return finger->at;
    }
    return std::nullopt;
  }
  if (ImGui::GetIO().WantCaptureMouse) {
    return std::nullopt;
  }
  return GetMousePosition();
}

bool Input::WalkHere() const {
  if (TouchScreen()) {
    return fingers_.tap().has_value();
  }
  return !ImGui::GetIO().WantCaptureMouse &&
         ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
}

float Input::CameraTurn(float seconds) const {
  float turn = 0.0f;
  if (!Typing() && IsKeyDown(KEY_Q)) {
    turn += kTurnSpeed * seconds;
  }
  if (!Typing() && IsKeyDown(KEY_E)) {
    turn -= kTurnSpeed * seconds;
  }
  // On the web raylib maps a second finger to the right mouse button.
  if (TouchScreen()) {
    return turn - fingers_.drag().x / PixelsPerPoint() * kDragTurn;
  }
  if (!ImGui::GetIO().WantCaptureMouse &&
      IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
    turn -= GetMouseDelta().x * kDragTurn;
  }
  return turn;
}

float Input::CameraTilt() const {
  if (TouchScreen()) {
    return fingers_.drag().y / PixelsPerPoint() * kDragTurn;
  }
  if (ImGui::GetIO().WantCaptureMouse ||
      !IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
    return 0.0f;
  }
  return GetMouseDelta().y * kDragTurn;
}

float Input::CameraZoom() const {
  if (TouchScreen()) {
    return 1.0f - 1.0f / fingers_.pinch();
  }
  if (ImGui::GetIO().WantCaptureMouse) {
    return 0.0f;
  }
  // Exponential, for equal notches in and out to cancel.
  return 1.0f - std::pow(1.0f - kZoomStep, wheel_);
}

}  // namespace nanommo
