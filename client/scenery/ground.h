#ifndef NANOMMO_CLIENT_SCENERY_GROUND_H_
#define NANOMMO_CLIENT_SCENERY_GROUND_H_

#include <raylib.h>

#include "client/render/triangles.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/castle/courts.h"
#include "client/scenery/paving.h"
#include "common/terrain/terrain.h"

namespace nanommo {

class GroundPaint;

/// up is the y of the ground's normal.
enum class Surface { kSand, kGrass, kRock, kSnow };
Surface SurfaceAt(float height, float up, const Belts& belts = {});

/// The surface's color, mixed with the next one's where the two meet.
Color GroundColor(const Look& look, float height, float up);

/// From 0 under the snow line to 1 over it.
float SnowShare(float height, const Belts& belts = {});

/// How much of that color is the grass's, from 0 to 1.
float GrassShare(float height, float up, const Belts& belts = {});

/// The share of the corners' own normals in a face's, which softens its facets.
inline constexpr float kGroundSmooth = 0.4f;

/// At a corner of the terrain's cells.
Vector3 GroundNormal(const Terrain& terrain, int i, int j);

/// As a corner of the ground's mesh has it, a little lighter or darker by its
/// place.
Color PatchyGroundColor(const Terrain& terrain, const Look& look, Vector3 at,
                        float up);

/// An oval that fades out to its rim, along and across in meters.
void AddMark(Triangles& triangles, const Terrain& terrain, Vector2 at,
             Vector2 way, float along, float across, Color earth, float share);

Color EarthOf(const Look& look);

/// Sunk under the cobbles of what's paved, with the land's earth beside them,
/// but for the cells that a castle's courts cover.
void AddGround(Triangles& triangles, const Terrain& terrain,
               const GroundPaint& paint, const Paved& paved, Color earth,
               int left, int top, int cells, const Courts* courts = nullptr);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_GROUND_H_
