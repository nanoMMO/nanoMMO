#ifndef NANOMMO_CLIENT_SCENERY_CROSSING_H_
#define NANOMMO_CLIENT_SCENERY_CROSSING_H_

#include <vector>

#include <raylib.h>

#include "client/render/camera.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/carpentry.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Flame of a taper or a lantern, on its wick. Height in meters.
struct TaperFlame {
  Vector3 at{};
  float tall = 1.0f;
  Color color = ORANGE;
};

/// Scenery of a land's crossing. Empty for a land without one.
struct CrossingScene {
  std::vector<Raised> pieces;
  std::vector<TaperFlame> flames;
  /// Scenery that the follow camera stays in front of.
  std::vector<Bulk> bulks;
};

CrossingScene RaiseCrossing(const Terrain& terrain, const world::Land& own);

/// Lights of the flames at full strength, at night.
std::vector<PointLight> FlameLights(const std::vector<TaperFlame>& flames);

/// Billboards, inside BeginMode3D and after the opaque scenery.
void DrawFlames(const std::vector<TaperFlame>& flames, const Camera3D& camera,
                const Atmosphere& atmosphere, float clock);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CROSSING_H_
