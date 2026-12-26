#ifndef NANOMMO_CLIENT_SCENERY_TERRITORY_H_
#define NANOMMO_CLIENT_SCENERY_TERRITORY_H_

#include <span>
#include <vector>

#include "common/terrain/terrain.h"

namespace nanommo {

/// A rectangle of the world in meters, the whole plane by default. A side at
/// kFar is open, the others are borders with a neighbor.
struct Territory {
  /// Past what a camera sees, and exact in a float of a shader.
  static constexpr float kFar = 1048576.0f;

  float west = -kFar;
  float north = -kFar;
  float east = kFar;
  float south = kFar;

  /// The west and north sides belong to it, the east and south ones don't.
  bool Has(float x, float z) const {
    return x >= west && x < east && z >= north && z < south;
  }

  bool operator==(const Territory&) const = default;
};

/// The square of a land's terrain.
Territory SquareOf(const Terrain& terrain);

/// Splits the plane into a rectangle around each tile, in their order. They
/// meet halfway between two tiles, or along a shared edge. The tiles don't
/// overlap.
///
/// ```
///           |
///       +---+---+        open
///       |   A   |
///   ----+-------+----    border along the shared edge
///       |   B   |
///       +---+---+        open
///           |
/// ```
std::vector<Territory> Divide(std::span<const Territory> tiles);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_TERRITORY_H_
