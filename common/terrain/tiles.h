#ifndef NANOMMO_COMMON_TERRAIN_TILES_H_
#define NANOMMO_COMMON_TERRAIN_TILES_H_

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "common/terrain/dunes.h"
#include "common/terrain/groves.h"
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

/// Width of the band around a seam in which two lands blend, which is about the
/// length of a neck. Meters.
constexpr float kBlendBand = 192.0f;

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

/// Share of the southern land of a seam at `z`, as in BlendAt().
float SouthShare(float seam, float z);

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

/// What a land has in its middle and by share on the necks to it too.
struct NeckRelief {
  /// Land::seed and Tile::middle of the land, which its noise starts from.
  uint32_t land_seed = 0;
  Place middle;
  /// See Relief in common/content/world.proto.
  float hills = 0.0f;
  float hill_scale = 90.0f;
  Dunes dunes;
};

/// Border of two tiles, from west to east at `z`.
struct Seam {
  float z = 0.0f;
  float sea_floor = 0.0f;
  Neck neck;
  Dyke dyke;
  NeckRelief north;
  NeckRelief south;
  /// From the northern land to the southern one, with a grove for each of them
  /// at the ends.
  std::vector<Grove> groves;
};

struct NeckRoad {
  float half = 0.0f;
  std::vector<Place> through;
};

/// What a tile has that the separate land hasn't. Its places are in the
/// world, which gives both tiles of a seam the same numbers to compute with.
struct TileJoin {
  /// Index into Lands().
  int land = 0;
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

/// Meters to the foot of a dyke's rock, negative on it. Infinity out of the
/// reach of one.
float FromDyke(uint32_t seed, const TileJoin& join, Place at);

/// Noise of a land's woods, which grow where it's high.
float WoodsNoise(uint32_t seed, LocalPlace at);
/// The same in the band of a seam, from both of its lands.
float JoinedWoods(uint32_t seed, const TileJoin& join, Place at);

/// Meters to the edge of the closest road over a neck, negative on it.
float FromJoinRoads(const TileJoin& join, Place at);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_TILES_H_
