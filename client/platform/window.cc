#include "client/platform/window.h"

#include <memory>
#include <string>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
#include <raylib.h>
#include "absl/memory/memory.h"
#include "absl/status/status.h"

#include "client/platform/mouse_buttons.h"

#ifdef __EMSCRIPTEN__
// Resolves with the time of the refresh in milliseconds. The timer keeps the
// connection alive in a hidden tab, which gets no refreshes. A browser shows
// the first frame after the first refresh, whose callback runs before that. The
// first call waits for another one, and clears the page's loading line.
// clang-format off
EM_ASYNC_JS(double, NextRefresh, (), {
  const refresh = () => new Promise((resolve) => {
    let timer = 0;
    const frame = requestAnimationFrame((at) => {
      clearTimeout(timer);
      resolve(at);
    });
    timer = setTimeout(() => {
      cancelAnimationFrame(frame);
      resolve(performance.now());
    }, 1000);
  });
  if (!Module["nanommoShown"]) {
    await refresh();
    Module["nanommoShown"] = true;
    Module["setStatus"]?.("");
  }
  return await refresh();
});
// Emscripten's GLFW doesn't pass on which GPU of two the page wants.
EM_JS(void, AskForTheFasterGpu, (), {
  const canvas = Module["canvas"];
  const get = canvas.getContext;
  canvas.getContext = (kind, attributes) =>
    get.call(canvas, kind,
             {...attributes, powerPreference: "high-performance"});
});
// Read by raylib-web-density.patch.
EM_JS(void, LimitPixelRatio, (double most), {
  Module["maxPixelRatio"] = most;
});
// clang-format on
#endif

namespace nanommo {

namespace {

constexpr int kBuffers = 64;
constexpr int kQuads = 2048;

// Frames per second, until set_rate().
constexpr int kRate = 60;

#ifdef __EMSCRIPTEN__
// Pixels per point. Phones have three, where a third is hard to see.
constexpr double kPixelRatio = 2.0;
#endif

rlRenderBatch LoadBatch() {
  // The default shader has no normals, and WebGL throws on location -1. As
  // raylib does for the default batch.
  int& normal = rlGetShaderLocsDefault()[RL_SHADER_LOC_VERTEX_NORMAL];
  const int before = normal;
  normal = RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL;
  const rlRenderBatch batch = rlLoadRenderBatch(kBuffers, kQuads);
  normal = before;
  return batch;
}

}  // namespace

Window::Window()
    : batch_(LoadBatch()),
      clock_(kRate),
#ifdef __EMSCRIPTEN__
      refreshes_(kRate),
#endif
      rate_(kRate) {
  rlSetRenderBatchActive(&batch_);
}

absl::StatusOr<std::unique_ptr<Window>> Window::Create(const std::string& title,
                                                       int width, int height,
                                                       Visibility visibility) {
  SetTraceLogLevel(LOG_WARNING);
  unsigned int flags = FLAG_WINDOW_RESIZABLE;
#ifndef __ANDROID__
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
#ifdef __EMSCRIPTEN__
  AskForTheFasterGpu();
  LimitPixelRatio(kPixelRatio);
#endif
  InitWindow(width, height, title.c_str());
  if (!IsWindowReady()) {
    return absl::UnavailableError("couldn't open the window");
  }
  // raylib closes the window on Escape by default.
  SetExitKey(KEY_NULL);
  HoldMouseButtons();
#ifdef __ANDROID__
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

bool Window::ShouldClose() const {
#ifdef __EMSCRIPTEN__
  // raylib's sleeps for 12 ms here, on top of the wait for the display.
  return closing_;
#else
  return closing_ || WindowShouldClose();
#endif
}

void Window::Close() { closing_ = true; }

void Window::set_rate(int rate) {
  if (rate == rate_) {
    return;
  }
  rate_ = rate;
  clock_.set_rate(rate);
#if defined(__EMSCRIPTEN__)
  refreshes_.set_rate(rate);
#elif defined(__ANDROID__)
  SetTargetFPS(rate);
#endif
}

void Window::EndFrame() {
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
  rlDrawRenderBatchActive();
  const double ready = GetTime();
  if (const double wait = clock_.ShowAt(ready) - ready; wait > 0.0) {
    WaitTime(wait);
  }
#endif
  EndDrawing();
#ifdef __EMSCRIPTEN__
  while (!refreshes_.Take(NextRefresh() / 1000.0)) {
  }
#endif
  PassMouseButtons();
  clock_.Show(GetTime());
}

}  // namespace nanommo
