#ifndef NANOMMO_CLIENT_SCENERY_UNDERWATER_H_
#define NANOMMO_CLIENT_SCENERY_UNDERWATER_H_

#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Meters that the eye is under the waves, or 0 over them and on land.
float Submerged(const Terrain& terrain, const Liquid& liquid, Vector3 eye,
                float seconds);

/// The atmosphere for an eye `down` meters under the surface. The fog is near
/// and in the color of the water, which also tints the light and the inks.
Atmosphere Underwater(Atmosphere air, const Liquid& liquid, float down);

/// Strength of the light that the waves gather, above 0 and up to 1 by day.
float LightUnder(const Atmosphere& water);

/// Slanted beams from the surface, fixed in the world. Needs blending.
void DrawShafts(const Camera3D& camera, const Atmosphere& water, float clock);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_UNDERWATER_H_
