#include "client/platform/device.h"

#include <optional>
#include <string>

#include <raylib.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace nanommo {

namespace {

#ifdef __EMSCRIPTEN__
// From nanommo_client.html?touch=1.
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

float pixels_per_point = 1.0f;

}  // namespace

bool TouchFrom(std::optional<bool> asked, bool coarse, bool touched) {
  return asked.value_or(coarse || touched);
}

bool TouchScreen() {
#ifdef __EMSCRIPTEN__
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
