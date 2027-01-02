#ifndef NANOMMO_COMMON_TERRAIN_HOUSE_ROOMS_H_
#define NANOMMO_COMMON_TERRAIN_HOUSE_ROOMS_H_

#include <cstdint>
#include <utility>
#include <vector>

#include "common/terrain/bridges.h"
#include "common/terrain/storeys.h"

namespace nanommo {

/// What stands in a HouseRoom with the back to a wall. Meters.
struct Furniture {
  enum class Kind : uint8_t {
    kShelf,
    kRack,
    kTable,
    kCounter,
    kBed,
    kChest,
    kBarrel,
    kSack,
    kAnvil,
    kRug,
    kHearth,
    kWardrobe,
    kDresser,
    kDesk,
    kBunk,
    kCradle,
    kLoom,
    kWheel,
    kBench,
    kPlant,
    kLogs
  };
  /// Quarter turns from the front by way of the right.
  enum class Wall : uint8_t { kFront, kRight, kBack, kLeft };

  Kind kind = Kind::kShelf;
  Wall wall = Wall::kBack;
  /// Middle, as HouseRoom::At() takes it.
  float across = 0.0f;
  float ahead = 0.0f;
  /// Along the wall and out of it.
  float half_wide = 0.0f;
  float half_deep = 0.0f;
  /// Bodies step over what is lower than Storeys::kKnee.
  float high = 0.0f;

  /// Half extents along `across` and `ahead`.
  std::pair<float, float> Half() const;
  /// Whether two pieces share some of the floor.
  bool Overlaps(const Furniture& other) const;
};

/// Ground floor of a house that players enter by the door. Meters, `across` to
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
  /// Middle of the doorway across the front, the half width as drawn, and the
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
  std::vector<Furniture> furniture;

  /// {across, ahead} of a place.
  std::pair<float, float> From(float at_x, float at_z) const;
  /// Inverse of From().
  std::pair<float, float> At(float across, float ahead) const;

  /// Whether a place is within the inner faces of the walls, moved out by
  /// `grow`.
  bool Has(float at_x, float at_z, float grow = 0.0f) const;
};

/// Floor, walls, furniture, steps and roof. The room needs a level.
StoreyPlan PlanOf(const HouseRoom& room, const GroundHeight& ground);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_HOUSE_ROOMS_H_
