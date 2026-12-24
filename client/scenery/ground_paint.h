#ifndef NANOMMO_CLIENT_SCENERY_GROUND_PAINT_H_
#define NANOMMO_CLIENT_SCENERY_GROUND_PAINT_H_

#include <vector>

#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "client/scenery/survey.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The colors of a land's ground, a color for each corner of its cells.
class GroundPaint {
 public:
  /// The colors that the heights and slopes give alone.
  GroundPaint(const Terrain& terrain, const Look& look);

  /// With the biome's floor and drifts and the land's roads over them.
  GroundPaint(const Terrain& terrain, const Look& look,
              const world::Biome& biome, const Survey& survey);

  /// In the colors of the rock behind the walls of the canyons.
  void AddRock(const Terrain& terrain, const world::Canyons& canyons);

  /// From 0 to the terrain's cells() along each side.
  Color At(int i, int j) const { return colors_[j * across_ + i]; }

 private:
  int across_ = 0;
  std::vector<Color> colors_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_GROUND_PAINT_H_
