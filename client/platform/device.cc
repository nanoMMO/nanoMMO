#include "client/platform/device.h"

#include <raylib.h>

#include <optional>
#include <string>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace nanommo {

namespace {

#ifdef __EMSCRIPTEN__
// What the page's address asks for, as in nanommo_client.html?touch=1, or
// none.
std::optional<bool> PageAsked() {
  const std::string asked = emscripten_run_script_string(
      "new URLSearchParams(window.location.search).get('touch') || ''");
  if (asked == "1") {
    return true;
  }
  if (asked == "0") {
    return false;
  }
  return std::nullopt;
}
#endif

// One, until the window says otherwise.
float pixels_per_point = 1.0f;

}  // namespace

bool TouchFrom(std::optional<bool> asked, bool coarse, bool touched) {
  return asked.value_or(coarse || touched);
}

bool TouchScreen() {
#ifdef __EMSCRIPTEN__
  // The address and the screen stay the same while the page is open, so
  // they're asked once.
  static const std::optional<bool> asked = PageAsked();
  static const bool coarse =
      emscripten_run_script_int(
          "window.matchMedia('(pointer: coarse)').matches ? 1 : 0") != 0;
  // raylib's page counts fingers alone, and a mouse is no finger.
  static bool touched = false;
  touched = touched || GetTouchPointCount() > 0;
  return TouchFrom(asked, coarse, touched);
#elif defined(__ANDROID__)
  return true;
#else
  return false;
#endif
}

float PixelsPerPoint() { return pixels_per_point; }

void SetPixelsPerPoint(float pixels) { pixels_per_point = pixels; }

}  // namespace nanommo
