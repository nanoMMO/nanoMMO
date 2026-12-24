#ifndef NANOMMO_COMMON_TERRAIN_HOUSE_ROOMS_H_
#define NANOMMO_COMMON_TERRAIN_HOUSE_ROOMS_H_

#include <utility>

#include "common/terrain/bridges.h"
#include "common/terrain/storeys.h"

namespace nanommo {

/// Ground floor of a house that players enter by its door. Meters, `across` to
/// the right of the front and `ahead` out of it.
///
/// ```
///   +----------------+
///   |    kWall       |
///   |   +--------+   |
///   |   |  room  |   |   kStorey, at `level`
///   |   +--    --+   |
///   +------|  |------+   ahead = half_z
///          |  |          slopes from `level` down to the ground
///          +--+          ahead = half_z + stoop_out
/// ```
struct HouseRoom {
  static constexpr int kStorey = 1;
  /// Thickness of the walls as drawn.
  static constexpr float kWall = 0.16f;

  /// Middle of the house. The yaw is in radians, clockwise from north.
  float x = 0.0f;
  float z = 0.0f;
  float yaw = 0.0f;
  float half_x = 0.0f;
  float half_z = 0.0f;
  /// Middle of the doorway across the front, its half width as drawn, and its
  /// height at the jambs.
  float door = 0.0f;
  float opening = 0.0f;
  float lintel = 0.0f;
  /// Of the floor over the highest ground under the house, and of the ceiling
  /// over the floor.
  float floor = 0.0f;
  float ceiling = 0.0f;
  /// Half width of the steps, and their depth.
  float stoop = 0.0f;
  float stoop_out = 0.0f;
  /// Of the roof over the highest ground under the house.
  float top = 0.0f;
  /// Height of the floor above the sea. Set by Terrain.
  float level = 0.0f;

  /// {across, ahead} of a place.
  std::pair<float, float> From(float at_x, float at_z) const;
  /// Inverse of From().
  std::pair<float, float> At(float across, float ahead) const;

  /// Whether a place is within the inner faces of the walls, moved out by
  /// `grow`.
  bool Has(float at_x, float at_z, float grow = 0.0f) const;
};

/// Floor, walls, steps and roof. The room needs its level.
StoreyPlan PlanOf(const HouseRoom& room, const GroundHeight& ground);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_HOUSE_ROOMS_H_
