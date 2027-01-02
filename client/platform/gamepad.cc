#include "client/platform/gamepad.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

#include <raylib.h>
#include <raymath.h>

#include "client/platform/key_table.h"

namespace nanommo {

namespace {

// As many as raylib reads.
constexpr int kPads = 4;

// Shares of the way to the edge of a stick. A worn one rests at up to 0.15.
constexpr float kDeadZone = 0.22f;
constexpr float kRunsFrom = 0.9f;
constexpr float kRunsTo = 0.75f;

struct Bound {
  PadButton at;
  Action action;
};

constexpr std::array kBound = std::to_array<Bound>({
    {{GAMEPAD_BUTTON_RIGHT_FACE_DOWN}, Action::kJump},
    {{GAMEPAD_BUTTON_RIGHT_FACE_RIGHT}, Action::kDash},
    {{GAMEPAD_BUTTON_RIGHT_FACE_LEFT}, Action::kUse},
    {{GAMEPAD_BUTTON_RIGHT_FACE_UP}, Action::kMount},
    {{GAMEPAD_BUTTON_LEFT_TRIGGER_1}, Action::kNextTarget},
    {{GAMEPAD_BUTTON_LEFT_THUMB}, Action::kRun},
    {{GAMEPAD_BUTTON_RIGHT_THUMB}, Action::kBag},
    {{GAMEPAD_BUTTON_MIDDLE_LEFT}, Action::kMap},
    {{GAMEPAD_BUTTON_RIGHT_TRIGGER_2}, Action::kSlot1},
    {{GAMEPAD_BUTTON_RIGHT_TRIGGER_1}, Action::kSlot2},
    {{GAMEPAD_BUTTON_LEFT_FACE_UP}, Action::kSlot3},
    {{GAMEPAD_BUTTON_LEFT_FACE_RIGHT}, Action::kSlot4},
    {{GAMEPAD_BUTTON_LEFT_FACE_DOWN}, Action::kSlot5},
    {{GAMEPAD_BUTTON_LEFT_FACE_LEFT}, Action::kSlot6},
    {{GAMEPAD_BUTTON_RIGHT_TRIGGER_2, true}, Action::kSlot7},
    {{GAMEPAD_BUTTON_RIGHT_TRIGGER_1, true}, Action::kSlot8},
    {{GAMEPAD_BUTTON_LEFT_FACE_UP, true}, Action::kSlot9},
    {{GAMEPAD_BUTTON_LEFT_FACE_RIGHT, true}, Action::kSlot10},
    {{GAMEPAD_BUTTON_LEFT_FACE_DOWN, true}, Action::kDrink},
});

std::optional<Action> ActionAt(int button, bool left_trigger) {
  const auto at = [button](bool trigger) {
    return std::ranges::find_if(kBound, [&](const Bound& bound) {
      return bound.at.button == button && bound.at.left_trigger == trigger;
    });
  };
  auto found = at(left_trigger);
  if (found == kBound.end()) {
    found = at(false);
  }
  return found == kBound.end() ? std::nullopt : std::optional(found->action);
}

int WindowKeyOf(int button, const Gamepad::Place& place) {
  switch (button) {
    case GAMEPAD_BUTTON_LEFT_FACE_UP:
      return place.focus ? KEY_UP : KEY_TAB;
    case GAMEPAD_BUTTON_LEFT_FACE_DOWN:
      return place.focus ? KEY_DOWN : KEY_TAB;
    case GAMEPAD_BUTTON_LEFT_FACE_LEFT:
      return place.focus ? KEY_LEFT : KEY_TAB;
    case GAMEPAD_BUTTON_LEFT_FACE_RIGHT:
      return place.focus ? KEY_RIGHT : KEY_TAB;
    case GAMEPAD_BUTTON_RIGHT_FACE_DOWN:
      return place.focus ? KEY_ENTER : KEY_TAB;
    case GAMEPAD_BUTTON_RIGHT_FACE_RIGHT:
      return KEY_ESCAPE;
    case GAMEPAD_BUTTON_LEFT_TRIGGER_1:
      return place.menu ? KEY_PAGE_UP : KEY_NULL;
    case GAMEPAD_BUTTON_RIGHT_TRIGGER_1:
      return place.menu ? KEY_PAGE_DOWN : KEY_NULL;
    default:
      return KEY_NULL;
  }
}

Vector2 StickOf(int pad, int axis) {
  return {GetGamepadAxisMovement(pad, axis),
          GetGamepadAxisMovement(pad, axis + 1)};
}

Vector2 Farther(Vector2 a, Vector2 b) {
  return Vector2LengthSqr(a) < Vector2LengthSqr(b) ? b : a;
}

}  // namespace

std::optional<PadState> ReadPads() {
  std::optional<PadState> state;
  for (int pad = 0; pad < kPads; ++pad) {
    if (!IsGamepadAvailable(pad)) {
      continue;
    }
    if (!state) {
      state.emplace();
    }
    for (std::size_t button = 1; button < kPadButtons; ++button) {
      if (IsGamepadButtonDown(pad, static_cast<int>(button))) {
        state->down.set(button);
      }
    }
    state->left = Farther(state->left, StickOf(pad, GAMEPAD_AXIS_LEFT_X));
    state->right = Farther(state->right, StickOf(pad, GAMEPAD_AXIS_RIGHT_X));
  }
  return state;
}

std::optional<PadButton> PadButtonOf(Action action) {
  const auto found = std::ranges::find(kBound, action, &Bound::action);
  return found == kBound.end() ? std::nullopt : std::optional(found->at);
}

Gamepad::Role Gamepad::RoleOf(int button, bool left_trigger,
                              const Place& place) {
  Role role{.fresh = true};
  if (button == GAMEPAD_BUTTON_MIDDLE_RIGHT) {
    role.key = KEY_ESCAPE;
  } else if (place.window || place.focus) {
    role.key = WindowKeyOf(button, place);
  }
  if (role.key == KEY_NULL) {
    role.action = ActionAt(button, left_trigger);
  }
  return role;
}

void Gamepad::Update(const std::optional<PadState>& state, const Place& place) {
  const PadState now = state.value_or(PadState{});
  const bool trigger = now.down.test(GAMEPAD_BUTTON_LEFT_TRIGGER_2);
  for (std::size_t button = 1; button < kPadButtons; ++button) {
    if (!now.down.test(button)) {
      roles_[button] = {};
    } else if (state_.down.test(button)) {
      roles_[button].fresh = false;
    } else {
      roles_[button] = RoleOf(static_cast<int>(button), trigger, place);
    }
  }
  state_ = now;
  const float pushed = Vector2Length(state_.left);
  runs_ = pushed > (runs_ ? kRunsTo : kRunsFrom);
  in_use_ = state && (in_use_ || state_.down.any() || pushed > kDeadZone ||
                      Vector2Length(state_.right) > kDeadZone);
}

bool Gamepad::Pressed(Action action) const {
  return std::ranges::any_of(roles_, [action](const Role& role) {
    return role.fresh && role.action == action;
  });
}

bool Gamepad::Held(Action action) const {
  return std::ranges::contains(roles_, std::optional(action), &Role::action);
}

bool Gamepad::KeyPressed(int key) const {
  return std::ranges::any_of(roles_, [key](const Role& role) {
    return role.fresh && role.key == key;
  });
}

bool Gamepad::KeyDown(int key) const {
  return std::ranges::contains(roles_, key, &Role::key);
}

Vector2 Gamepad::Walk() const {
  if (Vector2Length(state_.left) < kDeadZone) {
    return {0.0f, 0.0f};
  }
  return Vector2Normalize(state_.left);
}

Vector2 Gamepad::Look() const {
  const float pushed = std::min(Vector2Length(state_.right), 1.0f);
  if (pushed < kDeadZone) {
    return {0.0f, 0.0f};
  }
  const float share = (pushed - kDeadZone) / (1.0f - kDeadZone);
  const Vector2 way =
      Vector2Scale(Vector2Normalize(state_.right), share * share);
  const bool zooms = state_.down.test(GAMEPAD_BUTTON_LEFT_TRIGGER_2);
  return {way.x, zooms ? 0.0f : way.y};
}

float Gamepad::Zoom() const {
  const bool zooms = state_.down.test(GAMEPAD_BUTTON_LEFT_TRIGGER_2);
  return zooms && std::abs(state_.right.y) > kDeadZone ? -state_.right.y : 0.0f;
}

Gamepad& PlayersPad() {
  static Gamepad pad;
  return pad;
}

}  // namespace nanommo
