#ifndef NANOMMO_CLIENT_SCENERY_GROUND_H_
#define NANOMMO_CLIENT_SCENERY_GROUND_H_

#include <raylib.h>

#include "client/render/triangles.h"
#include "client/scenery/atmosphere.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// up is the y of the ground's normal.
enum class Surface { kSand, kGrass, kRock, kSnow };
Surface SurfaceAt(float height, float up);

/// The surface's color, mixed with the next one's where the two meet.
Color GroundColor(const Look& look, float height, float up);

/// An oval that fades out to its rim, along and across in meters.
void AddMark(Triangles& triangles, const Terrain& terrain, Vector2 at,
             Vector2 way, float along, float across, Color earth, float share);

Color EarthOf(const Look& look);

void AddGround(Triangles& triangles, const Terrain& terrain, const Look& look,
               int left, int top, int cells);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_GROUND_H_
