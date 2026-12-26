#ifndef NANOMMO_CLIENT_SCENERY_GROUND_H_
#define NANOMMO_CLIENT_SCENERY_GROUND_H_

#include <vector>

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

/// For the belts of colors, grass and plants. Floating islands are in the grass
/// belt at all heights.
float BeltHeight(const Terrain& terrain, float height);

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

/// The ground as it's drawn, at its corners and between them, for what stands
/// in it to blend into.
class Soil {
 public:
  Soil(const Terrain& terrain, const GroundPaint& paint, const Paved& paved,
       Color earth);

  struct Ground {
    Color color = WHITE;
    /// Bare or under litter, in the land's earth and a darker shade of what's
    /// there.
    Color litter = WHITE;
    /// The normal it's lit by.
    Vector3 up{0.0f, 1.0f, 0.0f};
  };
  Ground At(float x, float z) const;

  /// From 0 to the terrain's cells() along each side.
  Color CornerColor(int i, int j) const { return colors_[j * across_ + i]; }
  Vector3 CornerUp(int i, int j) const { return ups_[j * across_ + i]; }

  const Terrain& terrain() const { return terrain_; }
  float HeightAt(float x, float z) const { return terrain_.Height(x, z); }

 private:
  const Terrain& terrain_;
  Color earth_;
  int across_ = 0;
  std::vector<Color> colors_;
  std::vector<Vector3> ups_;
};

/// Sunk under the cobbles of what's paved, with the land's earth beside them,
/// but for the cells that a castle's courts cover.
void AddGround(Triangles& triangles, const Terrain& terrain, const Soil& soil,
               const Paved& paved, int left, int top, int cells,
               const Courts* courts);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_GROUND_H_
