#include "client/platform/input.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include "absl/base/no_destructor.h"

#include "client/platform/device.h"
#include "client/platform/text_field.h"
#include "client/platform/touch.h"

#ifdef __ANDROID__
#include "client/ports/android/keyboard.h"
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif

namespace nanommo {

namespace {

bool menu_has_keys = false;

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

Fingers& Touching() {
  static absl::NoDestructor<Fingers> fingers;
  return *fingers;
}

float wheel = 0.0f;

#ifdef __EMSCRIPTEN__
// Emscripten's GLFW rounds each wheel event up to a whole notch.
float turned = 0.0f;

bool OnWheel(int /*type*/, const EmscriptenWheelEvent* event, void* /*data*/) {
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
#endif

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

void ReadTouch(const TouchControls& controls) {
#ifdef __ANDROID__
  if (android::TakeCancelled()) {
    Touching().Cancel();
  }
#endif
  std::vector<TouchPoint> points;
  if (TouchScreen()) {
    for (int i = 0; i < GetTouchPointCount(); ++i) {
      points.push_back({.id = GetTouchPointId(i), .at = GetTouchPosition(i)});
    }
  }
  Touching().Update(points,
                    {.windows = Windows(),
                     .buttons = controls.Buttons(),
                     .stick = controls.stick},
                    GetFrameTime());
}

const Fingers& TouchFingers() { return Touching(); }

void ReadWheel() {
#ifdef __EMSCRIPTEN__
  static const bool listening =
      emscripten_set_wheel_callback("#canvas", nullptr, false, OnWheel) ==
      EMSCRIPTEN_RESULT_SUCCESS;
  if (listening) {
    wheel = turned;
    turned = 0.0f;
    return;
  }
#endif
  wheel = GetMouseWheelMove();
}

float WheelMove() { return wheel; }

bool Writing() {
  return ImGui::GetIO().WantTextInput || PageFields().editing().has_value();
}

bool Typing() { return menu_has_keys || Writing(); }

void GiveKeysToMenu(bool given) { menu_has_keys = given; }

bool EscapePressed() {
#ifdef __ANDROID__
  if (android::TakeBack()) {
    return true;
  }
#endif
  return IsKeyPressed(KEY_ESCAPE);
}

std::array<bool, DoubleTap::kKeys> MovementKeys() {
  std::array<bool, DoubleTap::kKeys> down{};
  if (!Typing()) {
    std::ranges::transform(kMovement, down.begin(), [](const MovementKey& of) {
      return IsKeyDown(of.key) || IsKeyDown(of.arrow);
    });
  }
  return down;
}

Vector3 MovementOf(int key) {
  const MovementKey& of = kMovement[static_cast<std::size_t>(key)];
  return {of.x, 0.0f, of.z};
}

Vector3 Movement() {
  Vector3 direction{0.0f, 0.0f, 0.0f};
  if (const Finger* thumb = Touching().Owned(Owner::kStick)) {
    direction = StickMovement(thumb->landed, thumb->at);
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

bool Running() {
  if (const Finger* thumb = Touching().Owned(Owner::kStick);
      thumb != nullptr && StickRunning(thumb->landed, thumb->at)) {
    return true;
  }
  return !Typing() && (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT));
}

bool AttackDiscHeld() { return Touching().Held(kAttackButton); }

bool Jumping() {
  return Touching().Held(kJumpButton) || (!Typing() && IsKeyDown(KEY_SPACE));
}

bool Dashing() {
  return Touching().Held(kDashButton) || (!Typing() && IsKeyDown(KEY_V));
}

float Rising() { return (Jumping() ? 1.0f : 0.0f) - (Dashing() ? 1.0f : 0.0f); }

std::optional<int> HotbarKey() {
  return Typing() ? std::nullopt : PressedHotbarKey();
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

bool HotbarKeyHeld(int slot) {
  return !Typing() && IsKeyDown(KeyOf(slot % kHotbarKeys));
}

bool ClickedWorld() {
  if (TouchScreen()) {
    return Touching().tap().has_value();
  }
  return !ImGui::GetIO().WantCaptureMouse &&
         IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

bool ClickHeld() {
  return !TouchScreen() && !ImGui::GetIO().WantCaptureMouse &&
         IsMouseButtonDown(MOUSE_BUTTON_LEFT);
}

std::optional<Vector2> PointerPosition() {
  if (TouchScreen()) {
    if (const std::optional<Vector2> tapped = Touching().tap()) {
      return tapped;
    }
    if (const Finger* finger = Touching().Owned(Owner::kWorld)) {
      return finger->at;
    }
    return std::nullopt;
  }
  if (ImGui::GetIO().WantCaptureMouse) {
    return std::nullopt;
  }
  return GetMousePosition();
}

bool WalkHere() {
  if (TouchScreen()) {
    return Touching().tap().has_value();
  }
  return !ImGui::GetIO().WantCaptureMouse &&
         ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
}

float CameraTurn(float seconds) {
  float turn = 0.0f;
  if (!Typing() && IsKeyDown(KEY_Q)) {
    turn += kTurnSpeed * seconds;
  }
  if (!Typing() && IsKeyDown(KEY_E)) {
    turn -= kTurnSpeed * seconds;
  }
  // On the web raylib maps a second finger to the right mouse button.
  if (TouchScreen()) {
    return turn - Touching().drag().x / PixelsPerPoint() * kDragTurn;
  }
  if (!ImGui::GetIO().WantCaptureMouse &&
      IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
    turn -= GetMouseDelta().x * kDragTurn;
  }
  return turn;
}

float CameraTilt() {
  if (TouchScreen()) {
    return Touching().drag().y / PixelsPerPoint() * kDragTurn;
  }
  if (ImGui::GetIO().WantCaptureMouse ||
      !IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
    return 0.0f;
  }
  return GetMouseDelta().y * kDragTurn;
}

float CameraZoom() {
  if (TouchScreen()) {
    return 1.0f - 1.0f / Touching().pinch();
  }
  if (ImGui::GetIO().WantCaptureMouse) {
    return 0.0f;
  }
  // Exponential, for equal notches in and out to cancel.
  return 1.0f - std::pow(1.0f - kZoomStep, wheel);
}

}  // namespace nanommo
