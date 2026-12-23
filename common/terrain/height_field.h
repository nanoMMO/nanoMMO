#ifndef NANOMMO_COMMON_TERRAIN_HEIGHT_FIELD_H_
#define NANOMMO_COMMON_TERRAIN_HEIGHT_FIELD_H_

#include <vector>

namespace nanommo {

/// Value within a grid cell, which is split in two triangles along the diagonal
/// from its northwest to its southeast corner. `east` and `south` are the
/// position in the cell, [0, 1]. The same on all machines.
inline float InCell(float east, float south, float nw, float ne, float sw,
                    float se) {
  if (east >= south) {
    return nw + (ne - nw) * east + (se - ne) * south;
  }
  return nw + (se - sw) * east + (sw - nw) * south;
}

/// Surface over a grid of corners, for a floor that is neither flat nor a ramp.
/// Meters.
struct HeightField {
  /// Northwest corner.
  float x0 = 0.0f;
  float z0 = 0.0f;
  float cell = 1.0f;
  /// Corners, at least 2.
  int across = 0;
  int down = 0;
  /// Of the corners, row by row from the northwest.
  std::vector<float> heights;
  /// Distances to the edge, negative inside.
  std::vector<float> outs;

  float x1() const { return x0 + cell * static_cast<float>(across - 1); }
  float z1() const { return z0 + cell * static_cast<float>(down - 1); }

  bool Has(float x, float z) const;
  float Height(float x, float z) const;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_HEIGHT_FIELD_H_
