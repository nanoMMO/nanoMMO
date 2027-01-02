#ifndef NANOMMO_CLIENT_SCENERY_GROUND_PAINT_H_
#define NANOMMO_CLIENT_SCENERY_GROUND_PAINT_H_

#include <vector>

#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "client/scenery/borderland.h"
#include "client/scenery/survey.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The two layers of the ground at a corner, which crag.glsl parts by a ragged
/// edge.
struct Slope {
  Color turf = BLANK;
  Color rock = BLANK;
  /// How much of it is bare rock, from 0 to 1. The colors are blank at 0.
  float bare = 0.0f;
};

/// The colors of a land's ground, a color for each corner of the cells.
class GroundPaint {
 public:
  /// The colors that the heights and slopes give alone.
  GroundPaint(const Terrain& terrain, const Look& look);

  /// With the biome's floor and drifts and the land's roads over them.
  /// Blends into the ground of the neighbors, and paints the dykes of the seams
  /// black.
  GroundPaint(const Terrain& terrain, const Look& look,
              const world::Biome& biome, const Survey& survey,
              const Borderland& borderland = {});

  /// In the colors of the rock behind the walls of the canyons.
  void AddRock(const Terrain& terrain, const world::Canyons& canyons);

  /// A share of the color of a field's rows under them, which shows from
  /// further away than the plants do.
  void AddRows(const Terrain& terrain, const world::PlowedField& field,
               const world::Biome& biome);

  /// From 0 to the terrain's cells() along each side.
  Color At(int i, int j) const { return colors_[j * across_ + i]; }
  const Slope& SlopeAt(int i, int j) const { return slopes_[j * across_ + i]; }

 private:
  void AddDykes(const Terrain& terrain);

  int across_ = 0;
  std::vector<Color> colors_;
  std::vector<Slope> slopes_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_GROUND_PAINT_H_
