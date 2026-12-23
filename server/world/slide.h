#ifndef NANOMMO_SERVER_WORLD_SLIDE_H_
#define NANOMMO_SERVER_WORLD_SLIDE_H_

#include <optional>

#include "common/terrain/coordinate.h"

namespace nanommo {

/// Moves toward a point, or along the obstacle in the way up to the contact.
/// `lands(from, x, z)` is the storey there, or nullopt if it's blocked, and
/// `put(x, z, storey)` moves `at`.
void Slide(Position& at, Coordinate to_x, Coordinate to_z, const auto& lands,
           const auto& put) {
  // Bisects to the point of contact. Stopping short would let the client's
  // shorter prediction steps diverge.
  const auto reach = [&lands, &put, &at](Coordinate want_x, Coordinate want_z) {
    // For a precision of 1.4 mm on a 0.35 m step.
    constexpr int kHalvings = 8;
    const Position from = at;
    const float dx = want_x - from.x;
    const float dz = want_z - from.z;
    float open_part = 0.0f;
    float shut_part = 1.0f;
    for (int halving = 0; halving < kHalvings; ++halving) {
      const float middle = (open_part + shut_part) / 2.0f;
      const Coordinate x = from.x + dx * middle;
      const Coordinate z = from.z + dz * middle;
      if (const std::optional<int> storey = lands(from, x, z)) {
        open_part = middle;
        put(x, z, *storey);
      } else {
        shut_part = middle;
      }
    }
  };
  if (const std::optional<int> both = lands(at, to_x, to_z)) {
    put(to_x, to_z, *both);
  } else if (const std::optional<int> along_x = lands(at, to_x, at.z)) {
    // Slide along x, then advance along z up to the obstacle.
    put(to_x, at.z, *along_x);
    reach(to_x, to_z);
  } else if (const std::optional<int> along_z = lands(at, at.x, to_z)) {
    put(at.x, to_z, *along_z);
    reach(to_x, to_z);
  } else {
    reach(to_x, to_z);
  }
}

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_SLIDE_H_
