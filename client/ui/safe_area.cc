#include "client/ui/safe_area.h"

#include <raylib.h>

#ifdef __ANDROID__
#include "client/ports/android/insets.h"
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

// From a probe that web/shell.html pads with env(safe-area-inset-*).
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
  // getComputedStyle lays the page out, which is slow each frame.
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
  // A phone turned end over end moves its cutout and keeps its size.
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
