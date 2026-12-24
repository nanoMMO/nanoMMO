#ifndef NANOMMO_CLIENT_UI_LOOKS_CRYSTAL_H_
#define NANOMMO_CLIENT_UI_LOOKS_CRYSTAL_H_

#include <cstdint>
#include <optional>
#include <vector>

#include <imgui.h>
#include <raylib.h>

#include "client/figures/animator.h"

namespace nanommo::looks {

/// The mark over the target, a long crystal that turns about its height. It
/// breaks when the target dies, and is gone at once when it's let go.
///
/// ```
///            pick                    MOTION_DEAD
///   nothing ------> turning (over) ---------------> broken_ (0.7 s)
///      ^               |
///      +---------------+  let go, or out of sight
/// ```
class Crystal {
 public:
  static constexpr float kFalls = 0.7f;

  /// Once a frame, before Draw().
  void Follow(const std::vector<Figure>& figures, uint32_t target,
              uint32_t target_player, float seconds);
  /// raised is in pixels, over what else hangs there.
  void Draw(ImDrawList* draw, const Camera3D& camera, float raised) const;

  std::optional<Vector3> over() const;
  int broken() const { return static_cast<int>(broken_.size()); }

 private:
  struct Mark {
    uint64_t who = 0;
    Vector3 at{};
    float age = 0.0f;
    float turned = 0.0f;
  };

  std::optional<Mark> mark_;
  std::vector<Mark> broken_;
};

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_CRYSTAL_H_
