#include "client/platform/window.h"

#include <memory>
#include <string>

#include <raylib.h>
#include "absl/memory/memory.h"
#include "absl/status/status.h"

#include "client/platform/device.h"

namespace nanommo {

absl::StatusOr<std::unique_ptr<Window>> Window::Create(const std::string& title,
                                                       int width, int height,
                                                       Visibility visibility) {
  SetTraceLogLevel(LOG_WARNING);
  unsigned int flags = FLAG_WINDOW_RESIZABLE;
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
  // raylib would draw a high-DPI canvas into a quarter of it.
  flags |= FLAG_WINDOW_HIGHDPI;
#endif
#ifdef __ANDROID__
  // Zero is the screen's own size, which leaves out raylib's bars on a phone.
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
#ifdef __ANDROID__
  // The screen's density over 160.
  SetPixelsPerPoint(GetWindowScaleDPI().y);
#endif
  // raylib closes the window on Escape.
  SetExitKey(KEY_NULL);
  SetTargetFPS(60);
  return absl::WrapUnique(new Window());
}

Window::~Window() { CloseWindow(); }

bool Window::ShouldClose() const { return closing_ || WindowShouldClose(); }

void Window::Close() { closing_ = true; }

}  // namespace nanommo
