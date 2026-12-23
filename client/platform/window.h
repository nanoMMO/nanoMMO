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
  /// Hidden for tests, which still need a GL context to render to textures.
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

  /// Ring of 32 vertex buffers. With a single one, each flush waits for the GPU
  /// to finish the previous draw, which took half of the frame time.
  rlRenderBatch batch_;

  bool closing_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_WINDOW_H_
