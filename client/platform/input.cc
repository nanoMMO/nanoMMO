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
#include <raymath.h>

#include "client/platform/device.h"
#include "client/platform/gamepad.h"
#include "client/platform/key_table.h"
#include "client/platform/text_field.h"
#include "client/platform/touch.h"

namespace nanommo {

namespace {

constexpr float kTurnSpeed = std::numbers::pi_v<float>;
constexpr float kTiltSpeed = 0.35f * std::numbers::pi_v<float>;

// Radians per point dragged.
constexpr float kDragTurn = 0.005f;

// Points that a click may move before it is a drag.
constexpr float kDragsFrom = 5.0f;

// Fraction of the distance per notch.
constexpr float kZoomStep = 0.1f;
// Notches a second of a gamepad's stick at the edge.
constexpr float kPadZoom = 9.0f;

// Points in a frame. A knock on the desk moves a mouse as well.
constexpr float kMouseMoves = 3.0f;

struct MovementKey {
  Action action = Action::kWalkAhead;
  float x = 0.0f;
  float z = 0.0f;
};

constexpr std::array<MovementKey, DoubleTap::kKeys> kMovement{{
    {.action = Action::kWalkAhead, .z = -1.0f},
    {.action = Action::kWalkBack, .z = 1.0f},
    {.action = Action::kWalkLeft, .x = -1.0f},
    {.action = Action::kWalkRight, .x = 1.0f},
}};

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

bool KeysOrMouse() {
  if (Vector2Length(GetMouseDelta()) > kMouseMoves ||
      GetMouseWheelMove() != 0.0f || GetTouchPointCount() > 0) {
    return true;
  }
  for (const int button : {MOUSE_BUTTON_LEFT, MOUSE_BUTTON_RIGHT}) {
    if (IsMouseButtonDown(button)) {
      return true;
    }
  }
  for (int key = KEY_SPACE; key <= KEY_KB_MENU; ++key) {
    if (IsKeyDown(key)) {
      return true;
    }
  }
  return false;
}

}  // namespace

bool Writing() {
  return ImGui::GetIO().WantTextInput || PageFields().editing().has_value() ||
         WaitingForKey();
}

bool Navigating() { return ImGui::GetIO().NavVisible; }

bool ForWindow(int key) {
  constexpr std::array kKeys = {KEY_TAB,  KEY_ENTER, KEY_KP_ENTER, KEY_SPACE,
                                KEY_LEFT, KEY_RIGHT, KEY_UP,       KEY_DOWN};
  return std::ranges::contains(kKeys, key);
}

bool WindowInFront() {
  constexpr ImGuiWindowFlags kOther =
      ImGuiWindowFlags_ChildWindow | ImGuiWindowFlags_Tooltip |
      ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoFocusOnAppearing;
  return std::ranges::any_of(ImGui::GetCurrentContext()->Windows,
                             [](const ImGuiWindow* window) {
                               return window->Active && !window->Hidden &&
                                      (window->Flags & kOther) == 0;
                             });
}

void Press::Start(Vector2 at) {
  at_ = at;
  dragged_ = false;
}

bool Press::Update(Vector2 at, bool down) {
  if (!at_) {
    return false;
  }
  dragged_ = dragged_ || Vector2Distance(*at_, at) > kDragsFrom;
  if (down) {
    return false;
  }
  at_.reset();
  return !dragged_;
}

bool CommandHeld() {
  return IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL) ||
         IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER);
}

std::optional<int> PressedCommandNumber() {
  for (int number = 1; CommandHeld() && number <= 9; ++number) {
    if (IsKeyPressed(KEY_ZERO + number)) {
      return number;
    }
  }
  return std::nullopt;
}

std::optional<int> PressedHotbarKey() {
  if (CommandHeld()) {
    return std::nullopt;
  }
  const bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
  for (int slot = 0; slot < kHotbarKeys; ++slot) {
    if (KeyPressed(SlotAction(slot))) {
      return shift ? slot + kHotbarKeys : slot;
    }
  }
  return std::nullopt;
}

Vector3 MovementOf(int key) {
  const MovementKey& of = kMovement[static_cast<std::size_t>(key)];
  return {of.x, 0.0f, of.z};
}

bool WalksBack(Vector3 movement, bool run, bool was) {
  // Tangents of the angles, the first with room for rounding.
  constexpr float kStarts = 1.01f;
  constexpr float kEnds = 1.43f;
  return !run && movement.z > 0.0f &&
         std::abs(movement.x) <= (was ? kEnds : kStarts) * movement.z;
}

float Turned(float turn, const ControlSettings& settings) {
  return turn * settings.camera_speed;
}

float Tilted(float tilt, const ControlSettings& settings) {
  return tilt * settings.camera_speed * (settings.tilt_turned ? -1.0f : 1.0f);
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

void Input::Read(const TouchControls& controls,
                 const ControlSettings& settings) {
  settings_ = settings;
  Gamepad& pad = PlayersPad();
  if (KeysOrMouse()) {
    pad.GiveWay();
  }
  pad.Update(IsWindowFocused() ? ReadPads() : std::nullopt,
             {.window = menu_has_keys_ || WindowInFront(),
              .focus = Navigating(),
              .menu = menu_has_keys_});
  pad_zoom_ = Typing() ? 0.0f : pad.Zoom() * kPadZoom * GetFrameTime();
  staying_.Update(MovementKeys(), !Typing() && KeyHeld(Action::kRun), settings);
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
  ground_clicked_ =
      ground_.Update(GetMousePosition(), IsMouseButtonDown(MOUSE_BUTTON_LEFT));
  if (!TouchScreen() && !ImGui::GetIO().WantCaptureMouse &&
      IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
    right_.Start(GetMousePosition());
  }
  menu_clicked_ =
      right_.Update(GetMousePosition(), IsMouseButtonDown(MOUSE_BUTTON_RIGHT));
#ifdef __EMSCRIPTEN__
  if (listening_) {
    wheel_ = std::exchange(turned_, 0.0f);
    return;
  }
#endif
  wheel_ = GetMouseWheelMove();
}

void Input::GiveKeysToMenu(bool given) {
  menu_has_keys_ = given;
  if (given) {
    Halt();
  }
}

bool Input::EscapePressed() {
#ifdef __ANDROID__
  if (keyboard_.TakeBack()) {
    return true;
  }
#endif
  return IsKeyPressed(KEY_ESCAPE) || PlayersPad().KeyPressed(KEY_ESCAPE);
}

std::array<bool, DoubleTap::kKeys> Input::MovementKeys() const {
  std::array<bool, DoubleTap::kKeys> down{};
  if (!Typing()) {
    std::ranges::transform(kMovement, down.begin(), [](const MovementKey& of) {
      return KeyHeld(of.action);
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
  if (staying_.walks() && !down[0]) {
    direction.z += kMovement[0].z;
  }
  if (!Typing()) {
    const Vector2 walk = PlayersPad().Walk();
    direction.x += walk.x;
    direction.z += walk.y;
  }
  return direction;
}

bool Input::Running() const {
  if (const Finger* thumb = fingers_.Owned(Owner::kStick);
      thumb != nullptr &&
      StickRunning(thumb->landed, thumb->at, PixelsPerPoint())) {
    return true;
  }
  return staying_.runs() || (!Typing() && PlayersPad().Runs());
}

bool Input::AttackDiscHeld() const { return fingers_.Held(kAttackButton); }

bool Input::Jumping() const {
  return fingers_.Held(kJumpButton) || (!Typing() && KeyHeld(Action::kJump));
}

bool Input::Dashing() const {
  return fingers_.Held(kDashButton) || (!Typing() && KeyHeld(Action::kDash));
}

bool Input::PickedNext() const {
  return !Typing() && !CommandHeld() && KeyPressed(Action::kNextTarget);
}

float Input::Rising() const {
  return (Jumping() ? 1.0f : 0.0f) - (Dashing() ? 1.0f : 0.0f);
}

std::optional<int> Input::HotbarKey() const {
  return Typing() ? std::nullopt : PressedHotbarKey();
}

bool Input::HotbarKeyHeld(int slot) const {
  return !Typing() && !CommandHeld() && KeyHeld(SlotAction(slot % kHotbarKeys));
}

bool Input::ClickedWorld() const {
  if (TouchScreen()) {
    return fingers_.tap().has_value();
  }
  return !ImGui::GetIO().WantCaptureMouse &&
         IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void Input::PressGround() {
  if (TouchScreen()) {
    ground_clicked_ = true;
    return;
  }
  ground_.Start(GetMousePosition());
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
  if (!Typing() && KeyHeld(Action::kTurnLeft)) {
    turn += kTurnSpeed * seconds;
  }
  if (!Typing() && KeyHeld(Action::kTurnRight)) {
    turn -= kTurnSpeed * seconds;
  }
  // On the web raylib maps a second finger to the right mouse button.
  if (TouchScreen()) {
    turn -= fingers_.drag().x / PixelsPerPoint() * kDragTurn;
  } else {
    turn -= Dragged().x * kDragTurn;
  }
  if (!Typing()) {
    turn -= PlayersPad().Look().x * kTurnSpeed * seconds;
  }
  return Turned(turn, settings_);
}

float Input::CameraTilt(float seconds) const {
  float tilt = 0.0f;
  if (!Typing() && KeyHeld(Action::kTiltUp)) {
    tilt += kTiltSpeed * seconds;
  }
  if (!Typing() && KeyHeld(Action::kTiltDown)) {
    tilt -= kTiltSpeed * seconds;
  }
  if (TouchScreen()) {
    tilt += fingers_.drag().y / PixelsPerPoint() * kDragTurn;
  } else {
    tilt += Dragged().y * kDragTurn;
  }
  if (!Typing()) {
    tilt -= PlayersPad().Look().y * kTiltSpeed * seconds;
  }
  return Tilted(tilt, settings_);
}

Vector2 Input::Dragged() const {
  const bool right =
      !ImGui::GetIO().WantCaptureMouse && IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
  return right || ground_.dragging() ? GetMouseDelta() : Vector2{0.0f, 0.0f};
}

float Input::CameraZoom() const {
  if (TouchScreen() && pad_zoom_ == 0.0f) {
    return 1.0f - 1.0f / fingers_.pinch();
  }
  const float wheel = ImGui::GetIO().WantCaptureMouse ? 0.0f : wheel_;
  // Exponential, for equal notches in and out to cancel.
  return 1.0f - std::pow(1.0f - kZoomStep, wheel + pad_zoom_);
}

}  // namespace nanommo
