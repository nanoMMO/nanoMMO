#ifndef NANOMMO_CLIENT_SCENERY_ROADS_H_
#define NANOMMO_CLIENT_SCENERY_ROADS_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/scenery/carpentry.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

struct RoadStep {
  /// East and south.
  Vector2 at{};
  /// The way it goes on, a meter long.
  Vector2 way{1.0f, 0.0f};
};

/// A step about each meter along the curve through the road's places.
std::vector<RoadStep> RoadPath(const world::Road& road);

struct Lantern {
  /// The post's foot on the ground, and the flame.
  Vector3 foot{};
  Vector3 flame{};
  /// The way the arm reaches, over the road.
  Vector2 arm{};
  uint32_t seed = 0;
};

/// Where the ground is free and dry, beside the roads of a land.
std::vector<Lantern> RoadLanterns(const Terrain& terrain,
                                  const world::Land& own);

/// The post, with the lamp that hangs from the arm.
BuiltParts BuildLantern(const Lantern& lantern);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_ROADS_H_
