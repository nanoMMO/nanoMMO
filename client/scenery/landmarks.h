#ifndef NANOMMO_CLIENT_SCENERY_LANDMARKS_H_
#define NANOMMO_CLIENT_SCENERY_LANDMARKS_H_

#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// In the stones of its land.
std::vector<Face> BuildLandmark(const Terrain& terrain,
                                const world::Stones& stones,
                                const world::Landmark& landmark);

/// The middle of a lighthouse's lamp.
Vector3 LampOf(const Terrain& terrain, const world::Landmark& landmark);

/// Two shafts of light that go round, inside BeginMode3D and after what's
/// solid. The turn is in radians, and the strength goes from 0 to 1.
void DrawBeams(Vector3 lamp, float turn, Color light, float strength,
               Vector3 eye);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_LANDMARKS_H_
