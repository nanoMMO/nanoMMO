#ifndef NANOMMO_CLIENT_RENDER_CURSOR_H_
#define NANOMMO_CLIENT_RENDER_CURSOR_H_

#include <array>
#include <optional>

#include "client/ui/looks/pointers.h"

struct GLFWcursor;

namespace nanommo {

enum class Pointing { kNothing, kNpc, kMonster, kItem, kGate, kTerminal };

/// Shows the pointers of looks/pointers.h as the window system's cursor, which
/// moves without waiting for a frame.
class Cursor {
 public:
  /// Call after the GUI is built, since ImGui's cursor has priority.
  void Update(Pointing pointing);

 private:
  void Show(looks::Pointer pointer);
  void Forget();

  std::optional<looks::Pointer> shown_;
  /// Pixels along an edge, which change with the screen's density.
  int side_ = 0;
#ifdef __EMSCRIPTEN__
  using Made = bool;
#else
  using Made = GLFWcursor*;
#endif
  /// By pointer, drawn when first shown.
  std::array<Made, looks::kPointers> made_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CURSOR_H_
