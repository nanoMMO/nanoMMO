#ifndef NANOMMO_CLIENT_SCENERY_GROUND_H_
#define NANOMMO_CLIENT_SCENERY_GROUND_H_

#include <raylib.h>

#include "client/render/triangles.h"
#include "client/scenery/atmosphere.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// What the ground is at the height, where the y of the ground's normal is up:
/// sand by the sea, snow up high, rock where it's high or steep, and grass
/// elsewhere.
enum class Surface { kSand, kGrass, kRock, kSnow };
Surface SurfaceAt(float height, float up);

/// The surface's colour in the look, mixed with the next surface's where
/// the two meet.
Color GroundColor(const Look& look, float height, float up);

/// The two triangles in each cell of a square of cells, from the cell at
/// left and top, in the look's colours, by height and slope.
/// A patch of bare earth where something meets the ground, as an oval of
/// colour over the ground that fades out to its rim, `along` metres long in
/// the way `way` points across the ground and `across` wide, at most as
/// strong as the share.
void AddMark(Triangles& triangles, const Terrain& terrain, Vector2 at,
             Vector2 way, float along, float across, Color earth, float share);

/// The earth of the land's look, which marks show where things stand.
Color EarthOf(const Look& look);

void AddGround(Triangles& triangles, const Terrain& terrain, const Look& look,
               int left, int top, int cells);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_GROUND_H_
