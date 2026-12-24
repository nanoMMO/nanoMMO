#include "client/platform/window.h"

#include <memory>
#include <string>

#include <raylib.h>
#include "absl/memory/memory.h"
#include "absl/status/status.h"

#include "client/platform/device.h"

namespace nanommo {

namespace {

constexpr int kBuffers = 32;
constexpr int kQuads = 2048;

// Frames per second.
constexpr int kRate = 60;

rlRenderBatch LoadBatch() {
  // The default shader has no normals, and WebGL throws on location -1. As
  // raylib does for its batch.
  int& normal = rlGetShaderLocsDefault()[RL_SHADER_LOC_VERTEX_NORMAL];
  const int before = normal;
  normal = RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL;
  const rlRenderBatch batch = rlLoadRenderBatch(kBuffers, kQuads);
  normal = before;
  return batch;
}

}  // namespace

Window::Window() : batch_(LoadBatch()), clock_(kRate) {
  rlSetRenderBatchActive(&batch_);
}

absl::StatusOr<std::unique_ptr<Window>> Window::Create(const std::string& title,
                                                       int width, int height,
                                                       Visibility visibility) {
  SetTraceLogLevel(LOG_WARNING);
  unsigned int flags = FLAG_WINDOW_RESIZABLE;
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
  // With HIGHDPI, raylib's web build renders into a quarter of the canvas.
  flags |= FLAG_WINDOW_HIGHDPI;
#endif
#ifdef __ANDROID__
  // 0 means the native size, without raylib's letterboxing.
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
  // GetWindowScaleDPI() is the density over 160 dpi here.
  SetPixelsPerPoint(GetWindowScaleDPI().y);
#endif
  // raylib closes the window on Escape by default.
  SetExitKey(KEY_NULL);
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
  SetTargetFPS(kRate);
#endif
  WakeSooner();
  return absl::WrapUnique(new Window());
}

Window::~Window() {
  rlSetRenderBatchActive(nullptr);
  rlUnloadRenderBatch(batch_);
  CloseWindow();
}

bool Window::ShouldClose() const { return closing_ || WindowShouldClose(); }

void Window::Close() { closing_ = true; }

void Window::EndFrame() {
  // A browser and Android wait for the display.
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
  rlDrawRenderBatchActive();
  const double ready = GetTime();
  if (const double wait = clock_.ShowAt(ready) - ready; wait > 0.0) {
    WaitTime(wait);
  }
#endif
  EndDrawing();
  clock_.Show(GetTime());
}

}  // namespace nanommo
