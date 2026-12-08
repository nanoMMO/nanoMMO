#include "client/window.h"

#include <raylib.h>

#include <memory>
#include <string>

#include "absl/memory/memory.h"
#include "absl/status/status.h"

namespace nanommo {

absl::StatusOr<std::unique_ptr<Window>> Window::Create(const std::string& title,
                                                       int width, int height,
                                                       Visibility visibility) {
  SetTraceLogLevel(LOG_WARNING);
  // Any size the player drags it to, as the interface follows its height.
  unsigned int flags = FLAG_WINDOW_RESIZABLE;
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
  // A high-DPI screen gets all its pixels. In a browser, raylib draws a
  // high-DPI canvas into a quarter of it, so the page draws at its own size
  // and the browser scales it up. On Android raylib's sizes are the screen's
  // pixels already.
  flags |= FLAG_WINDOW_HIGHDPI;
#endif
#ifdef __ANDROID__
  // A phone's window is its screen. raylib fits another size into it with
  // bars beside it, and takes zero to mean the screen's own.
  width = 0;
  height = 0;
#endif
  if (visibility == Visibility::kHidden) {
    flags |= FLAG_WINDOW_HIDDEN;
  }
  SetConfigFlags(flags);
  InitWindow(width, height, title.c_str());
  if (!IsWindowReady()) {
    return absl::UnavailableError("couldn't open the window");
  }
  // raylib closes the window on Escape. In a game, Escape closes menus.
  SetExitKey(KEY_NULL);
  SetTargetFPS(60);
  return absl::WrapUnique(new Window());
}

Window::~Window() { CloseWindow(); }

bool Window::ShouldClose() const { return closing_ || WindowShouldClose(); }

void Window::Close() { closing_ = true; }

}  // namespace nanommo
