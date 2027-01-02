#ifndef NANOMMO_CLIENT_RENDER_NEXT_TARGET_H_
#define NANOMMO_CLIENT_RENDER_NEXT_TARGET_H_

#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/render/picking.h"

namespace nanommo {

/// Whether a point lies within the picture of a camera. aspect is the width
/// over the height.
bool OnScreen(const Camera3D& camera, float aspect, Vector3 at);

/// Goes through the targets on the screen with one key, from the nearest to the
/// farthest.
///
/// ```
///   you   A   B      C
///   press 1   A
///   press 2       B            A was picked before
///   press 3              C
///   press 4   A                all were, which starts it again
/// ```
///
/// Those that move keep their turn, since it goes by who was picked and not by
/// a place in the order.
class NextTarget {
 public:
  struct View {
    Camera3D camera;
    float aspect = 1.0f;
    Hostility hostility;
  };

  /// nullptr if there is none within kFar. now is in seconds.
  const Figure* Pick(std::span<const Figure> figures, const View& view,
                     double now);

  /// Meters from the player.
  static constexpr float kFar = 40.0f;
  /// Seconds without a press until the nearest comes first again.
  static constexpr double kForgets = 4.0;

 private:
  /// Whether it's a monster, and the id.
  using Who = std::pair<bool, uint32_t>;

  std::vector<Who> picked_;
  double pressed_at_ = 0.0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_NEXT_TARGET_H_
