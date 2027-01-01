#ifndef NANOMMO_CLIENT_SCENERY_GROUND_H_
#define NANOMMO_CLIENT_SCENERY_GROUND_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/borderland.h"
#include "client/scenery/castle/courts.h"
#include "client/scenery/ground_paint.h"
#include "client/scenery/paving.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// up is the y of the ground's normal.
enum class Surface { kSand, kGrass, kRock, kSnow };
Surface SurfaceAt(float height, float up, const Belts& belts = {});

/// What crag.glsl parts by a ragged edge, or both of them mixed.
enum class Layer { kMixed, kTurf, kRock };

/// The surface's color, mixed with the next one's where the two meet.
Color GroundColor(const Look& look, float height, float up,
                  Layer layer = Layer::kMixed);

/// From 0 under the snow line to 1 over it.
float SnowShare(float height, const Belts& belts = {});

/// How much of that color is the grass's, from 0 to 1.
float GrassShare(float height, float up, const Belts& belts = {},
                 Layer layer = Layer::kMixed);

/// How much of the ground is bare rock, from 0 to 1, by its height and by how
/// steep it is.
float BareShare(float height, float up, const Belts& belts);

/// The share of the corners' normals in a face's, which softens its facets.
inline constexpr float kGroundSmooth = 0.4f;

/// At a corner of the terrain's cells.
Vector3 GroundNormal(const Terrain& terrain, int i, int j);

/// As a corner of the ground's mesh has it, a little lighter or darker by its
/// place.
Color PatchyGroundColor(const Terrain& terrain, const Look& look, Vector3 at,
                        float up);
/// For the look and the origin of a neighbor.
Color PatchyGroundColor(const Terrain& terrain, const NoiseOrigin& origin,
                        const Look& look, Vector3 at, float up,
                        Layer layer = Layer::kMixed);

/// An oval that fades out to its rim, along and across in meters.
void AddMark(Triangles& triangles, const Terrain& terrain, Vector2 at,
             Vector2 way, float along, float across, Color earth, float share);

Color EarthOf(const Look& look);

/// The look of a land where cobbles or flagstones cover its ground, for what a
/// skill breaks out of it.
Look UnderStones(Look look, Color stone);

/// Dust off the ground at a place, in one of two tones by `i`. Green grass
/// gives the dust of the earth under it.
Color DustOn(const Terrain& terrain, const Look& look, Vector3 at,
             uint32_t i = 0);

/// Stones out of the ground at a place, in one of four tones of the land's rock
/// by `i`, with some of the ground's color on them.
Color StoneOn(const Terrain& terrain, const Look& look, Vector3 at, uint32_t i);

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
  const Slope& CornerSlope(int i, int j) const {
    return slopes_[j * across_ + i];
  }
  Vector3 CornerUp(int i, int j) const { return ups_[j * across_ + i]; }

  const Terrain& terrain() const { return terrain_; }
  float HeightAt(float x, float z) const { return terrain_.Height(x, z); }

 private:
  const Terrain& terrain_;
  Color earth_;
  int across_ = 0;
  std::vector<Color> colors_;
  std::vector<Slope> slopes_;
  std::vector<Vector3> ups_;
};

/// Sunk under the cobbles of what's paved, with the land's earth beside them,
/// but for the cells that a castle's courts cover.
void AddGround(Triangles& triangles, const Terrain& terrain, const Soil& soil,
               const Paved& paved, int left, int top, int cells,
               const Courts* courts);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_GROUND_H_
