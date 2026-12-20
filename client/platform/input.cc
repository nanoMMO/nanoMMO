#include "client/platform/input.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <cmath>
#include <numbers>
#include <optional>
#include <vector>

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

// Half a turn a second.
constexpr float kTurnSpeed = std::numbers::pi_v<float>;

// For each pixel the mouse moves.
constexpr float kDragTurn = 0.005f;

// A notch of the wheel brings the camera a tenth of the way closer.
constexpr float kZoomStep = 0.1f;

// The fingers on the screen, which last to the end of the program without
// being destroyed, as the style guide asks of a static with a destructor.
Fingers& Touching() {
  static absl::NoDestructor<Fingers> fingers;
  return *fingers;
}

// The wheel's turn this frame, in notches, up and away from the player being
// positive.
float wheel = 0.0f;

#ifdef __EMSCRIPTEN__
// A page's wheel events as they come, in notches, until the next frame takes
// them. Emscripten's GLFW rounds each event up to a whole notch, and raylib
// keeps the last of a frame's, so a trackpad, which sends many small events a
// second, would zoom a notch on most frames.
float turned = 0.0f;

bool OnWheel(int /*type*/, const EmscriptenWheelEvent* event, void* /*data*/) {
  // A browser counts down the page as positive, and a notch as about 100
  // pixels or three lines.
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

// The GUI's windows, as they were last frame, where a finger that lands is
// the GUI's, apart from those the mouse goes through, such as a tooltip.
// NoInputs would leave out the HUD's too, as it has NoNav's bits.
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

bool Typing() {
  return ImGui::GetIO().WantTextInput || PageFields().editing().has_value();
}

bool EscapePressed() {
#ifdef __ANDROID__
  if (android::TakeBack()) {
    return true;
  }
#endif
  return IsKeyPressed(KEY_ESCAPE);
}

Vector3 Movement() {
  const auto down = [](int key, int arrow) {
    return IsKeyDown(key) || IsKeyDown(arrow);
  };

  Vector3 direction{0.0f, 0.0f, 0.0f};
  // A thumb on the stick walks the way it's pushed.
  if (const Finger* thumb = Touching().Owned(Owner::kStick)) {
    direction = StickMovement(thumb->landed, thumb->at);
  }
  if (Typing()) {
    return direction;
  }
  if (down(KEY_W, KEY_UP)) {
    direction.z -= 1.0f;
  }
  if (down(KEY_S, KEY_DOWN)) {
    direction.z += 1.0f;
  }
  if (down(KEY_A, KEY_LEFT)) {
    direction.x -= 1.0f;
  }
  if (down(KEY_D, KEY_RIGHT)) {
    direction.x += 1.0f;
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

bool Attacking() {
  return Touching().Held(kAttackButton) || (!Typing() && IsKeyDown(KEY_SPACE));
}

std::optional<int> HotbarKey() {
  if (Typing()) {
    return std::nullopt;
  }
  const bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
  // raylib's KEY_ONE to KEY_NINE follow each other, as in ASCII.
  for (int slot = 0; slot < 9; ++slot) {
    if (IsKeyPressed(KEY_ONE + slot)) {
      return shift ? slot + 9 : slot;
    }
  }
  return std::nullopt;
}

bool ClickedWorld() {
  if (TouchScreen()) {
    return Touching().tap().has_value();
  }
  return !ImGui::GetIO().WantCaptureMouse &&
         IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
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
  // A page calls a second finger the right button, so on a touch screen the
  // world's finger drags the camera round in its place.
  if (TouchScreen()) {
    return turn - Touching().drag().x / PixelsPerPoint() * kDragTurn;
  }
  // The mouse is the GUI's while it's over one of its windows.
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
  // Two fingers spread twice as far apart bring it twice as close.
  if (TouchScreen()) {
    return 1.0f - 1.0f / Touching().pinch();
  }
  if (ImGui::GetIO().WantCaptureMouse) {
    return 0.0f;
  }
  // Notches in and the same notches out come back to the same distance.
  return 1.0f - std::pow(1.0f - kZoomStep, wheel);
}

}  // namespace nanommo
