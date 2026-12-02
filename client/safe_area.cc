#include "client/safe_area.h"

#include <raylib.h>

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
  // changes size, and not each frame.
  static int width = -1;
  static int height = -1;
  static SafeArea safe;
  if (GetScreenWidth() != width || GetScreenHeight() != height) {
    width = GetScreenWidth();
    height = GetScreenHeight();
    safe = {.left = static_cast<float>(nanommo_safe_inset("paddingLeft")),
            .top = static_cast<float>(nanommo_safe_inset("paddingTop")),
            .right = static_cast<float>(nanommo_safe_inset("paddingRight")),
            .bottom = static_cast<float>(nanommo_safe_inset("paddingBottom"))};
  }
  return safe;
#else
  return {};
#endif
}

}  // namespace nanommo
