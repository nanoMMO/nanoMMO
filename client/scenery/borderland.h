#ifndef NANOMMO_CLIENT_SCENERY_BORDERLAND_H_
#define NANOMMO_CLIENT_SCENERY_BORDERLAND_H_

#include <cstddef>
#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "common/content/scatter.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"
#include "common/terrain/tiles.h"

namespace nanommo {

/// The way from a tile into the neighbors. It reads the content, since a
/// neighbor may not be loaded, and it's empty for a separate land.
///
/// ```
///   grounds   northern land   stretch   stretch   southern land
///                    |-----------|---------|-----------|
///   South()          0          0.24      0.5          1
///                    |<----------- kBlendBand -------->|
/// ```
class Borderland {
 public:
  /// Ground of one of the two lands, or of a Continent.Stretch between them.
  struct Ground {
    /// South() where it's alone.
    float at = 0.0f;
    NoiseOrigin origin;
    /// Without the air and the sea of a stretch.
    Look look;
    world::Floor floor;
    world::Turf turf;
    /// Null for a stretch.
    const world::Biome* biome = nullptr;
  };

  struct Neighbor {
    int land = 0;
    NoiseOrigin origin;
    /// Never null.
    const world::Biome* biome = nullptr;
    /// Of the seam in between, and whether the neighbor is south of it.
    float seam = 0.0f;
    bool south = false;
    /// Color of the road over the seam, as in world::Road.
    uint32_t road = 0;
    world::Stones stones;
    /// From north to south, with the two lands at the ends.
    std::vector<Ground> grounds;
  };

  /// Species of a grove at a seam, with what the colors are multiplied with.
  struct Grown {
    world::Wild wild;
    Color tint{255, 255, 255, 255};
  };

  /// The two grounds of a place, as an index of the northern one and the part
  /// that the next one has.
  struct Mix {
    std::size_t north = 0;
    float next = 0.0f;
  };

  Borderland() = default;
  /// `land` is an index into Lands() and `world` outlives this.
  Borderland(const Terrain& terrain, int land, const world::World& world);

  bool empty() const { return neighbors_.empty(); }
  /// From north to south.
  const std::vector<Neighbor>& neighbors() const { return neighbors_; }
  /// In the order of Tree::wild, which goes on with them after the species of
  /// the land.
  const std::vector<Grown>& grown() const { return grown_; }

  /// Share of a neighbor at a place, from 0 to 1. See BlendAt().
  float Share(const Neighbor& neighbor, float x, float z) const;
  /// Share of the southern land with a ragged edge, which is the same in both
  /// tiles of a seam. Exactly 0 and 1 past the band.
  float South(const Neighbor& neighbor, float x, float z) const;
  static Mix MixAt(const Neighbor& neighbor, float south);
  /// `own` is the look of the land of the tile. The air and the sea stay.
  Look LookAt(const Look& own, float x, float z) const;

  /// Part of the places of a neighbor's plants that have one, and of those of
  /// the land of the tile. Few of both grow on the stretches in between.
  float Plants(const Neighbor& neighbor, float x, float z) const;
  float OwnPlants(float x, float z) const;

 private:
  uint32_t world_seed_ = 0;
  std::vector<Neighbor> neighbors_;
  std::vector<Grown> grown_;
};

/// Share of the land of a terrain at `z`, as in BlendAt(). 1 without seams.
float ShareAt(const Terrain& terrain, float z);

/// 0 at a seam of the terrain and 1 from `reach` meters on, for what a tile
/// can't know of the things past the seam. 1 on a land without seams.
float FromSeams(const Terrain& terrain, float z, float reach);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_BORDERLAND_H_
