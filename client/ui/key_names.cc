#include "client/ui/key_names.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>
#include "absl/strings/ascii.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_replace.h"

#include "client/i18n/translations.h"
#include "client/platform/gamepad.h"
#include "client/platform/key_table.h"

namespace nanommo {

namespace {

constexpr std::array kNamed = std::to_array<std::pair<int, const char*>>({
    {KEY_SPACE, N_("Space")},
    {KEY_LEFT_SHIFT, N_("Shift")},
    {KEY_UP, N_("Up")},
    {KEY_DOWN, N_("Down")},
    {KEY_LEFT, N_("Left")},
    {KEY_RIGHT, N_("Right")},
    {KEY_BACKSPACE, N_("Backspace")},
    {KEY_INSERT, N_("Insert")},
    {KEY_DELETE, N_("Delete")},
    {KEY_HOME, N_("Home")},
    {KEY_END, N_("End")},
    {KEY_PAGE_UP, N_("Page up")},
    {KEY_PAGE_DOWN, N_("Page down")},
    {KEY_CAPS_LOCK, N_("Caps lock")},
    {KEY_SCROLL_LOCK, N_("Scroll lock")},
    {KEY_NUM_LOCK, N_("Num lock")},
    {KEY_PAUSE, N_("Pause")},
});

// As on an Xbox controller. Up, Down, Left and Right are on the d-pad.
constexpr std::array<const char*, kPadButtons> kButtons = {
    "",   N_("Up"), N_("Right"), N_("Down"), N_("Left"), "Y",
    "B",  "A",      "X",         "LB",       "LT",       "RB",
    "RT", "Back",   "Xbox",      "Start",    "L3",       "R3"};

std::string ButtonName(int button) {
  const char* name = kButtons[static_cast<std::size_t>(button)];
  return button <= GAMEPAD_BUTTON_LEFT_FACE_LEFT ? Tr(name) : name;
}

}  // namespace

std::string KeyName(int key) {
  const auto named =
      std::ranges::find(kNamed, key, &std::pair<int, const char*>::first);
  if (named != kNamed.end()) {
    return Tr(named->second);
  }
  if (key >= KEY_F1 && key <= KEY_F12) {
    return absl::StrCat("F", key - KEY_F1 + 1);
  }
  if (key >= KEY_KP_0 && key <= KEY_KP_9) {
    return absl::StrCat(Tr("Pad"), " ", key - KEY_KP_0);
  }
#ifdef __EMSCRIPTEN__
  // raylib has no names in a browser, and a call writes a warning to the
  // console of the page.
  const char* printed = nullptr;
#else
  // In the layout of the keyboard.
  const char* printed = IsWindowReady() ? GetKeyName(key) : nullptr;
#endif
  if (printed != nullptr && *printed != '\0') {
    return absl::AsciiStrToUpper(printed);
  }
  if (key > KEY_SPACE && key <= KEY_GRAVE) {
    return std::string(1, static_cast<char>(key));
  }
  return absl::StrCat("#", key);
}

std::string KeyName(Action action) {
  if (PlayersPad().in_use()) {
    if (const std::optional<PadButton> at = PadButtonOf(action)) {
      return absl::StrCat(at->left_trigger ? "LT " : "",
                          ButtonName(at->button));
    }
  }
  return KeyName(KeysInUse().Of(action));
}

std::string Keyed(const char* text, std::span<const Action> actions) {
  std::vector<std::pair<std::string, std::string>> names;
  names.reserve(actions.size());
  for (const Action action : actions) {
    names.emplace_back(absl::StrCat("$", names.size()), KeyName(action));
  }
  return absl::StrReplaceAll(Tr(text), names);
}

}  // namespace nanommo
