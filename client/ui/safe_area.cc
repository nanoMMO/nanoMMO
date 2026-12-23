#include "client/ui/safe_area.h"

#include <raylib.h>

#ifdef __ANDROID__
#include "client/ports/android/insets.h"
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

// Reads the padding of #safe-area in ports/web/shell.html, set
// to env(safe-area-inset-*).
EM_JS(double, nanommo_safe_inset, (const char* side), {
  const probe = document.getElementById('safe-area');
  if (!probe) {
    return 0;
  }
  return parseFloat(getComputedStyle(probe)[UTF8ToString(side)]) || 0;
});
#endif

namespace nanommo {

SafeArea ScreenSafeArea() {
#ifdef __EMSCRIPTEN__
  // getComputedStyle() forces a page layout, so poll it once
  // per second or on resize.
  static int width = -1;
  static int height = -1;
  static double asked = -1.0;
  static SafeArea safe;
  if (GetScreenWidth() != width || GetScreenHeight() != height ||
      GetTime() - asked >= 1.0) {
    width = GetScreenWidth();
    height = GetScreenHeight();
    asked = GetTime();
    safe = {.left = static_cast<float>(nanommo_safe_inset("paddingLeft")),
            .top = static_cast<float>(nanommo_safe_inset("paddingTop")),
            .right = static_cast<float>(nanommo_safe_inset("paddingRight")),
            .bottom = static_cast<float>(nanommo_safe_inset("paddingBottom"))};
  }
  return safe;
#elif defined(__ANDROID__)
  // Rotating by 180 degrees moves the cutout without a resize,
  // so poll once per second.
  static double asked = -1.0;
  static SafeArea safe;
  if (asked < 0.0 || GetTime() - asked >= 1.0) {
    asked = GetTime();
    safe = android::Insets();
  }
  return safe;
#else
  return {};
#endif
}

}  // namespace nanommo
