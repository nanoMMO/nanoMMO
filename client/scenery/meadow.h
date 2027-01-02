#ifndef NANOMMO_CLIENT_SCENERY_MEADOW_H_
#define NANOMMO_CLIENT_SCENERY_MEADOW_H_

#include <span>
#include <vector>

#include "client/scenery/atmosphere.h"
#include "client/scenery/borderland.h"
#include "client/scenery/brooks.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Where a land's grass grows, from the land's seed and the world file.
class Meadow {
 public:
  /// In meters, a square of the map and a tile that's drawn or left out whole.
  static constexpr float kCell = 1.0f;
  static constexpr float kTile = 8.0f;
  static constexpr float kNear = 2.0f;

  struct Spot {
    /// The share of the blades that grow, from 0 to 1.
    float cover = 0.0f;
    /// From 0 in the short grass to 1 in the tall.
    float tall = 0.0f;
    /// The share of their height that feet have left them.
    float vigor = 1.0f;
    /// In meters from the bark of the nearest tree or from a stone wall, up to
    /// kNear.
    float wood = kNear;
  };

  struct Tile {
    /// The most of the spots in it.
    float cover = 0.0f;
    float tall = 0.0f;
    /// Of the ground, in meters.
    float lowest = 0.0f;
    float highest = 0.0f;
  };

  /// The land is a place in Lands(). On the way to a neighbor the turf is that
  /// of the grounds there.
  Meadow(const Terrain& terrain, const world::Turf& turf,
         const world::Land& own, int land, std::span<const Brook> brooks = {},
         const Borderland& borderland = {});

  /// Squares along each side.
  int side() const { return side_; }
  const std::vector<Spot>& spots() const { return spots_; }
  /// Between the middles of the four squares round it.
  Spot At(float x, float z) const;

  /// Tiles along each side.
  int tiles() const { return tiles_; }
  const Tile& TileAt(int i, int j) const { return map_[j * tiles_ + i]; }

 private:
  /// From the row `first` up to `last`, with the noise of `origin`.
  void Sow(const Terrain& terrain, const world::Turf& turf, const Belts& belts,
           const NoiseOrigin& origin, int first, int last,
           std::vector<Spot>& spots) const;
  void SowNeighbors(const Terrain& terrain, const Borderland& borderland);
  /// Thins and lowers it under trees.
  void Shade(const Terrain& terrain, const world::Turf& turf);
  void Fence(const world::Land& own);
  void Wear(const Terrain& terrain, const world::Land& own, int land);
  void Water(std::span<const Brook> brooks);
  void Tally(const Terrain& terrain);

  /// Of a square.
  Place Middle(int i, int j) const {
    return {.x = corner_.x + (i + 0.5f) * kCell,
            .z = corner_.z + (j + 0.5f) * kCell};
  }
  /// Calls visit(spot, x, z) for the squares that far round a place.
  template <typename Visit>
  void Around(float x, float z, float reach, const Visit& visit);
  /// Noise for the edges of what's bare, that many meters across.
  float Ragged(float x, float z, float across) const;
  /// Bare within `bare` of a place, and as it was from `full` on.
  void Clear(float x, float z, float bare, float full);

  Place middle_;
  Place corner_;
  uint32_t seed_ = 0;
  int side_ = 0;
  int tiles_ = 0;
  std::vector<Spot> spots_;
  std::vector<Tile> map_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_MEADOW_H_
