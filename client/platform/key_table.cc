#include "client/platform/key_table.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

#include <imgui.h>
#include <raylib.h>

#include "client/platform/gamepad.h"
#include "client/platform/input.h"

namespace nanommo {

namespace {

struct Usual {
  std::string_view code;
  int key;
  // A second key, while no action has it.
  int other = KEY_NULL;
};

// In the order of Action.
constexpr std::array<Usual, kActions> kUsual = {{
    {"walk_ahead", KEY_W},
    {"walk_back", KEY_S},
    {"walk_left", KEY_A},
    {"walk_right", KEY_D},
    {"run", KEY_LEFT_SHIFT},
    {"jump", KEY_SPACE},
    {"dash", KEY_V},
    {"next_target", KEY_R},
    {"use", KEY_F},
    {"drink", KEY_B},
    {"slot_1", KEY_ONE},
    {"slot_2", KEY_TWO},
    {"slot_3", KEY_THREE},
    {"slot_4", KEY_FOUR},
    {"slot_5", KEY_FIVE},
    {"slot_6", KEY_SIX},
    {"slot_7", KEY_SEVEN},
    {"slot_8", KEY_EIGHT},
    {"slot_9", KEY_NINE},
    {"slot_10", KEY_ZERO},
    {"turn_left", KEY_Q, KEY_LEFT},
    {"turn_right", KEY_E, KEY_RIGHT},
    {"tilt_up", KEY_UP},
    {"tilt_down", KEY_DOWN},
    {"character", KEY_C},
    {"bag", KEY_I},
    {"skills", KEY_P},
    {"quests", KEY_T},
    {"map", KEY_M},
    {"crafting", KEY_K},
    {"party", KEY_Y},
    {"guild", KEY_G},
    {"friends", KEY_L},
    {"mount", KEY_X},
    {"help", KEY_H},
    {"settings", KEY_O},
    {"photo", KEY_Z},
    {"numbers", KEY_N},
}};

KeyTable& Table() {
  static KeyTable table;
  return table;
}

// The frame of ImGui.
int& Waited() {
  static int frame = -1;
  return frame;
}

int Left(int key) { return key == KEY_RIGHT_SHIFT ? KEY_LEFT_SHIFT : key; }

// raylib's IsKeyPressed or IsKeyDown, for the keys of an action.
bool Any(Action action, bool (*is)(int key)) {
  const int key = KeysInUse().Of(action);
  const int other = kUsual[static_cast<std::size_t>(action)].other;
  if (Navigating() && ForWindow(key)) {
    return false;
  }
  return is(key) || (key == KEY_LEFT_SHIFT && is(KEY_RIGHT_SHIFT)) ||
         (other != KEY_NULL && !Navigating() && !KeysInUse().ActionOf(other) &&
          is(other));
}

}  // namespace

KeyTable::KeyTable() {
  std::ranges::transform(kUsual, keys_.begin(), &Usual::key);
}

std::optional<Action> KeyTable::ActionOf(int key) const {
  const auto found = std::ranges::find(keys_, Left(key));
  if (found == keys_.end()) {
    return std::nullopt;
  }
  return static_cast<Action>(found - keys_.begin());
}

bool KeyTable::Give(Action action, int key) {
  key = Left(key);
  if (!MayHave(key)) {
    return false;
  }
  if (const std::optional<Action> had = ActionOf(key)) {
    keys_[Index(*had)] = Of(action);
  }
  keys_[Index(action)] = key;
  return true;
}

bool KeyTable::MayHave(int key) {
  constexpr std::array<int, 16> kTaken = {
      KEY_NULL,          KEY_ESCAPE,     KEY_ENTER,
      KEY_KP_ENTER,      KEY_TAB,        KEY_F5,
      KEY_F11,           KEY_BACK,       KEY_LEFT_CONTROL,
      KEY_RIGHT_CONTROL, KEY_LEFT_SUPER, KEY_RIGHT_SUPER,
      KEY_LEFT_ALT,      KEY_RIGHT_ALT,  KEY_PRINT_SCREEN,
      KEY_KB_MENU};
  return key >= KEY_SPACE && key <= KEY_KB_MENU &&
         !std::ranges::contains(kTaken, key);
}

std::string_view CodeOf(Action action) {
  return kUsual[static_cast<std::size_t>(action)].code;
}

std::optional<Action> ActionNamed(std::string_view code) {
  const auto found = std::ranges::find(kUsual, code, &Usual::code);
  if (found == kUsual.end()) {
    return std::nullopt;
  }
  return static_cast<Action>(found - kUsual.begin());
}

const KeyTable& KeysInUse() { return Table(); }

void UseKeys(const KeyTable& keys) { Table() = keys; }

bool KeyPressed(Action action) {
  return Any(action, IsKeyPressed) || PlayersPad().Pressed(action);
}

bool KeyHeld(Action action) {
  return Any(action, IsKeyDown) || PlayersPad().Held(action);
}

std::optional<int> PressedKey() {
  for (int key = KEY_SPACE; key <= KEY_KB_MENU; ++key) {
    if (IsKeyPressed(key) && KeyTable::MayHave(key)) {
      return key;
    }
  }
  return std::nullopt;
}

void WaitForKey() { Waited() = ImGui::GetFrameCount(); }

bool WaitingForKey() { return Waited() == ImGui::GetFrameCount(); }

}  // namespace nanommo
