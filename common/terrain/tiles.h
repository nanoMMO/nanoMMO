#ifndef NANOMMO_COMMON_TERRAIN_TILES_H_
#define NANOMMO_COMMON_TERRAIN_TILES_H_

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "common/terrain/place.h"

namespace nanommo {

/// Side of a land. Meters.
constexpr float kTileSize = 512.0f;

/// A land's place in the continent, whose tiles lie in a row from north to
/// south. See Continent in common/content/world.proto.
struct Tile {
  /// Index into Lands().
  int land = 0;
  Place middle;
};

/// Width of the band around a seam in which two lands blend. Meters.
constexpr float kBlendBand = 96.0f;

struct LandShare {
  int land = 0;
  float share = 0.0f;
};

/// Share of each land in the ground, the plants, the light and the weather at a
/// place, first of the tile that has it and then of the closest one next to it.
/// They add up to 1.
///
/// ```
///   share  1 -------.             .------- 1
///                    '-.  0.5  .-'
///                        '-.-'
///                    .-'   |  '-.
///          0 -------'      |     '------- 0
///                   |<- kBlendBand ->|
///                         seam
/// ```
std::array<LandShare, 2> BlendAt(std::span<const Tile> tiles, Place at);

/// See Continent.Dyke in common/content/world.proto. Meters.
struct Dyke {
  /// 0 for none.
  float width = 0.0f;
  float lowest = 0.0f;
  float highest = 0.0f;
  float gap = 0.0f;
};

/// See Continent.Neck in common/content/world.proto. Meters.
struct Neck {
  /// The road from one end of the raised ground to the other.
  std::vector<Place> line;
  float width = 0.0f;
  float height = 0.0f;
};

/// Border of two tiles, from west to east at `z`.
struct Seam {
  float z = 0.0f;
  float sea_floor = 0.0f;
  Neck neck;
  Dyke dyke;
};

struct NeckRoad {
  float half = 0.0f;
  std::vector<Place> through;
};

/// What a tile has that the land on its own hasn't. Its places are in the
/// world, which gives both tiles of a seam the same numbers to compute with.
struct TileJoin {
  /// Terrain::middle() of the tile.
  Place middle;
  /// Land::seed, which the seeds of the seams leave out.
  uint32_t land_seed = 0;
  std::vector<Seam> seams;
  /// Roads over the necks, which trees and rocks keep off.
  std::vector<NeckRoad> roads;

  bool empty() const { return seams.empty(); }
};

/// Height of the neck, the dyke and the sea floor, from the world seed and the
/// place in the world alone. Both tiles have it at their seam, to the bit.
float SeamHeight(uint32_t world_seed, const Seam& seam, Place at);

/// `land` with the seams of its tile. `seed` is the terrain's.
///
/// ```
///   land ----.                                .---- land of the next tile
///             '-. SmoothMax() .------.  .-'
///                '-----------'  neck  '-'
///                   |<- kSewn ->|<- kSewn ->|
///                   0           1           0   share of SeamHeight()
///                              seam
/// ```
float JoinedHeight(uint32_t seed, const TileJoin& join, LocalPlace at,
                   float land);

/// Height of the dyke where it's too steep to walk on, or minus infinity.
float DykeTop(uint32_t seed, const TileJoin& join, Place at);

/// Meters to the edge of the closest road over a neck, negative on it.
float FromJoinRoads(const TileJoin& join, Place at);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_TILES_H_
