#ifndef NANOMMO_COMMON_TERRAIN_DAIS_H_
#define NANOMMO_COMMON_TERRAIN_DAIS_H_

#include <array>

#include "common/terrain/place.h"
#include "common/terrain/storeys.h"

namespace nanommo {

/// See Dais in common/content/world.proto. Meters.
///
/// ```
///   seen from above            seen from the side
///
///       x|=====|x
///     o--+-----+--o              []        []
///    x|           |x             []        []   pillar_height
///   ==+     .     +==            []________[]
///   ==+           +==          _/|          |\_     rise
///    x|           |x          <-->    <----->
///     o--+-----+--o           run      half
///       x|=====|x  stairs, with posts for fires beside them
/// ```
struct Dais {
  static constexpr int kStorey = 1;
  /// Width of the walls beside a flight.
  static constexpr float kCheek = 0.5f;

  Place middle;
  float half = 0.0f;
  float rise = 0.0f;
  float stairs = 0.0f;
  float run = 0.0f;
  float pillar = 0.0f;
  float pillar_height = 0.0f;
  float post = 0.0f;
  float post_height = 0.0f;

  bool empty() const { return half <= 0.0f; }
  /// From the middle to the foot of the stairs.
  float reach() const { return half + run; }
  /// From the middle of a flight to the far side of the posts.
  float beside() const { return stairs / 2.0f + kCheek + post; }
  /// The middles of the four pillars.
  std::array<Place, 4> Pillars() const;
  /// The middles of the two posts of each flight, on the ground in the corner
  /// between it and the platform.
  std::array<Place, 8> Posts() const;
};

/// `floor` is the height of the level ground around it.
StoreyPlan PlanOf(const Dais& dais, float floor);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_DAIS_H_
