#ifndef NANOMMO_COMMON_CONTENT_CONTINENT_H_
#define NANOMMO_COMMON_CONTENT_CONTINENT_H_

#include <cstdint>
#include <optional>
#include <vector>

#include "absl/status/status.h"

#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"
#include "common/terrain/tiles.h"

namespace nanommo {

/// Checks World.continent. The lands have been checked before.
absl::Status CheckContinent(const world::World& world);

/// From north to south. `land` of a Tile is the index into World.lands.
std::vector<Tile> TilesOf(const world::World& world);

/// nullopt for a land outside of the continent.
std::optional<Tile> TileOf(const world::World& world, int land);

/// LandOf() with the land's part of the roads over the necks, and without the
/// landmarks in the sea where a neck comes up. The same as LandOf() outside of
/// the continent.
world::Land JoinedLandOf(const world::World& world, int land);

/// ShapeOf() with the necks and seams of the land's tile, for a Terrain around
/// Tile::middle. The same as ShapeOf() outside of the continent.
IslandShape JoinedShapeOf(const world::World& world, int land);

/// The terrains of the continent from north to south, for a WorldGround. `seed`
/// is the world's.
std::vector<Terrain> JoinedTerrainsOf(const world::World& world, uint32_t seed);
/// Species of the groves at the seams of a land's tile, in the order of
/// Tree::wild, which goes on with them after those of the land.
struct GroveWild {
  world::Wild wild;
  /// Index of the seam in TileJoin::seams, and of the grove in Seam::groves.
  int seam = 0;
  int grove = 0;
};
std::vector<GroveWild> GroveWildsOf(const world::World& world, int land);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_CONTINENT_H_
