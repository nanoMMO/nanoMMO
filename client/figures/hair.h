#ifndef NANOMMO_CLIENT_FIGURES_HAIR_H_
#define NANOMMO_CLIENT_FIGURES_HAIR_H_

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include <raylib.h>

#include "common/content/figures.pb.h"

namespace nanommo {

/// In head radii from the middle, x to the figure's left, y up and z forward.
struct Haircut {
  struct Corner {
    Vector3 at{};
    Vector3 normal{};
    /// As a share of the hair's color.
    float shade = 1.0f;
    /// From 0 at one edge of the lock to 1 at the other.
    float across = 0.5f;
  };

  std::vector<Corner> corners;
  /// Counterclockwise from outside.
  std::vector<std::array<int, 3>> triangles;
  /// The lock that a triangle is on, or -1 for what lies under them.
  std::vector<int> locks;
};

/// Lays the locks of a style, layer by layer.
///
/// ```
///        crown                 a root is a share `at` of the way from the
///    front ._._. parting       parting to the hairline, and the lock goes on
///      .-'  | | '-.            that way, down over the locks under it
///     /  \  | |  / \
///    |    v v v v   |  hairline
/// ```
///
/// `body` is the rest of the figure, as a distance that's negative inside,
/// which the locks keep out of.
Haircut Grow(const figures::Locks& style,
             const std::function<float(Vector3)>& body);

/// The brightness of a lock, which differs by `way` for people with the same
/// style.
float ToneOf(int lock, uint32_t way);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_HAIR_H_
