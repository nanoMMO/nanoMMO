#ifndef NANOMMO_COMMON_TERRAIN_GROUND_H_
#define NANOMMO_COMMON_TERRAIN_GROUND_H_

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "common/terrain/coordinate.h"
#include "common/terrain/place.h"
#include "common/terrain/terrain.h"
#include "common/terrain/tiles.h"

namespace nanommo {

/// Ground of a World, which is one land or a row of joined tiles. Each place
/// has one Terrain that answers for it, along with the rules of its land.
///
/// ```
///   north  +----------+
///          |          |   At(x, z) --> Terrain::Height(), Step(), shape()...
///          +----------+   a seam belongs to the tile south of it
///          |          |
///          +----------+
///          |          |   Inside() keeps bodies off the outer edges
///   south  +----------+
/// ```
///
/// Refers to the tiles, which have to outlive it.
class WorldGround {
 public:
  // NOLINTNEXTLINE(runtime/explicit,google-explicit-constructor)
  WorldGround(const Terrain& land) : tiles_(&land, 1) {}

  /// From north to south, all but a single one of them with a TileJoin.
  explicit WorldGround(std::span<const Terrain> tiles);

  std::span<const Terrain> tiles() const { return tiles_; }
  bool joined() const { return tiles_.size() > 1; }

  const Terrain& At(float x, float z) const { return tiles_[IndexAt(x, z)]; }
  const Terrain& At(Position at) const {
    return At(at.x.metres(), at.z.metres());
  }

  /// Index into tiles().
  std::size_t IndexAt(float x, float z) const;

  /// The tile of a land by its index into Lands(), or the one there is.
  /// CHECK-fails for a land without a tile.
  const Terrain& Of(int land) const;

  /// Between the outer edges.
  Place middle() const;
  /// From middle() to where a body can get. Meters.
  float reach_x() const { return tiles_.front().edge(); }
  float reach_z() const;

  /// The closest place inside the outer edges.
  Position Inside(Coordinate x, Coordinate z) const;

  /// The place, or the closest one to it on its storey that can be walked on,
  /// to half a meter. Unset without one within `reach` meters.
  std::optional<Position> WalkableBy(Position at, float reach) const;

  /// Highest level of a flyer, which goes from one land's to the next by
  /// BlendAt(). At the seam to a land without one, it's 0.
  ///
  /// ```
  ///    ceiling ____
  ///                '.
  ///          0 ------'.-------- a flyer is down by here
  ///                    '.____
  ///   -ceiling       seam      no ceiling
  /// ```
  float CeilingAt(float x, float z) const;

  /// Whether no floor, wall or depth of water separates two positions within
  /// melee range.
  bool Meets(Position a, Position b) const;

  /// Whether the storeys leave a line from one chest to the other.
  bool Sees(Position a, Position b) const;

 private:
  std::span<const Terrain> tiles_;
  /// Of tiles_, for BlendAt(). Empty for a separate land.
  std::vector<Tile> row_;
  /// Highest ceiling of the lands, which one without counts below 0.
  float highest_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_GROUND_H_
