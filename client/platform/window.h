#ifndef NANOMMO_CLIENT_PLATFORM_WINDOW_H_
#define NANOMMO_CLIENT_PLATFORM_WINDOW_H_

#include <memory>
#include <string>

#include <raylib.h>
#include <rlgl.h>
#include "absl/status/statusor.h"

namespace nanommo {

class Window {
 public:
  /// raylib needs a window even to draw into a texture, and tests hide theirs.
  enum class Visibility { kShown, kHidden };

  static absl::StatusOr<std::unique_ptr<Window>> Create(
      const std::string& title, int width, int height,
      Visibility visibility = Visibility::kShown);
  ~Window();

  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;

  bool ShouldClose() const;

  void Close();

 private:
  Window();

  /// Has many buffers in turn. With one, each flush in a frame waits for the
  /// GPU to be done with the last, which took half the time of a frame.
  rlRenderBatch batch_;

  bool closing_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_WINDOW_H_
