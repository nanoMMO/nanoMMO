#ifndef NANOMMO_COMMON_TERRAIN_FORT_H_
#define NANOMMO_COMMON_TERRAIN_FORT_H_

#include <array>
#include <utility>

#include "common/terrain/place.h"
#include "common/terrain/storeys.h"

namespace nanommo {

/// Rectangle on the ground, turned by a unit vector. Meters.
struct TurnedBox {
  Place middle;
  /// To the right of `ahead`, and along it.
  float half_wide = 0.0f;
  float half_deep = 0.0f;
  std::array<float, 2> ahead = {0.0f, -1.0f};

  Place At(float aside, float along) const;
  /// {aside, along} of a place, the inverse of At().
  std::pair<float, float> From(Place at) const;
  /// From the edge, negative inside.
  float Away(Place at) const;
};

/// See Fort in common/content/world.proto. Meters.
///
/// ```
///   seen from above, `ahead` is up         seen from the side
///
///          [T]  [T]        gate towers
///   =======[T]  [T]=======  front wall           _
///   |                    |                      | |  tall
///   |        yard        |                      | |
///   |       ______       |                      | |
///   |______|stairs|______|  run          ______ | |
///   |                    |             _/  rise | |
///   |      platform      |  deep      |_|_______|_|
///   |____________________|             run  yard
/// ```
///
/// The rock of the canyons closes the sides and the back.
struct Fort {
  static constexpr int kStorey = 1;
  /// Of the posts beside the head of the stairs, half the side and the height
  /// over the platform.
  static constexpr float kPost = 0.42f;
  static constexpr float kPostTall = 1.15f;

  /// Between the inner faces of the walls.
  TurnedBox yard;
  float thick = 0.0f;
  float tall = 0.0f;
  float gate = 0.0f;
  /// Of the opening under the lintel.
  float lintel = 0.0f;
  /// Side of a gate tower.
  float tower = 0.0f;
  float tower_tall = 0.0f;
  float rise = 0.0f;
  float deep = 0.0f;
  float stairs = 0.0f;
  float run = 0.0f;

  bool empty() const { return yard.half_wide <= 0.0f; }
  /// Along `ahead`, of the front edge of the platform and the foot of the
  /// stairs.
  float edge() const { return deep - yard.half_deep; }
  float foot() const { return edge() + run; }
  /// The middle of the front wall along `ahead`.
  float front() const { return yard.half_deep + thick / 2.0f; }
  /// The right gate tower, from the middle of the gate.
  float beside() const { return (gate + tower) / 2.0f; }
  /// {aside, along} of the post on the left, for -1, or on the right, for 1.
  std::pair<float, float> Post(float side) const {
    return {side * (stairs / 2.0f + 0.6f), edge() - kPost};
  }
};

/// `floor` is the height of the level ground in the yard.
StoreyPlan PlanOf(const Fort& fort, float floor);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_FORT_H_
