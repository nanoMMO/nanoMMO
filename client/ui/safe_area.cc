#include "client/ui/safe_area.h"

#include <raylib.h>

#ifdef __ANDROID__
#include "client/ports/android/insets.h"
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

// One side's inset, from the probe's padding, which the page's CSS sets to
// env(safe-area-inset-*) (web/shell.html).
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
  // getComputedStyle lays the page out, so it's asked again when the screen
  // changes size and once a second, and not each frame. A page in the iPhone
  // app learns its insets a moment after its first frames, at the same size.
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
  // Asked once a second, and not as the screen changes size, as a phone
  // turned end over end keeps its size and moves its cutout to the other
  // side, which Android tells an app nothing of.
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
