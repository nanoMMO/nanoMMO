#ifndef NANOMMO_COMMON_TERRAIN_BOX_GRID_H_
#define NANOMMO_COMMON_TERRAIN_BOX_GRID_H_

#include <cstdint>
#include <span>
#include <vector>

namespace nanommo {

/// Rectangle along the axes, with its edges in it. Meters.
struct Bounds {
  float x0 = 0.0f;
  float z0 = 0.0f;
  float x1 = 0.0f;
  float z1 = 0.0f;

  bool Has(float x, float z) const {
    return x >= x0 && x <= x1 && z >= z0 && z <= z1;
  }
};

/// Finds the boxes round a place without a look at each of them.
///
/// ```
///   +---+---+---+
///   |  aaaa |   |     first_        0 1 2 2 ...
///   +--aaaa-+---+     overlapping_  a a b ...
///   |   | bbbb  |
///   +---+-bbbb--+     a square lists the boxes that it overlaps
/// ```
class BoxGrid {
 public:
  /// Side of a square in meters.
  static constexpr float kSquare = 8.0f;

  BoxGrid() = default;
  explicit BoxGrid(std::span<const Bounds> boxes);

  /// Ascending indexes of the boxes that overlap the square of the place. Has
  /// all those that the place is in.
  std::span<const uint16_t> Around(float x, float z) const;

 private:
  int Column(float x) const;
  int Row(float z) const;

  Bounds all_;
  int across_ = 0;
  // By square, where its boxes start in overlapping_, and the end of the last.
  std::vector<uint32_t> first_;
  std::vector<uint16_t> overlapping_;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_BOX_GRID_H_
