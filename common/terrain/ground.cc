#include "common/terrain/ground.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "absl/log/check.h"

#include "common/terrain/storeys.h"

namespace nanommo {

namespace {

struct Chest {
  const Terrain& tile;
  Position at;
};

// Whether the storeys of a tile leave the line between two chests free.
bool Clear(const Storeys* storeys, const Chest& from, const Chest& to) {
  if (storeys == nullptr) {
    return true;
  }
  const auto [from_x, from_z] = PlaceOf(from.at);
  const auto [to_x, to_z] = PlaceOf(to.at);
  if (!storeys->Has(from_x, from_z) && !storeys->Has(to_x, to_z)) {
    return true;
  }
  const float level = from.tile.Level(from.at);
  const float other = to.tile.Level(to.at);
  if (from.at.storey != to.at.storey &&
      std::abs(level - other) > Terrain::kLevel) {
    return false;
  }
  // Above a table and below the top of a doorway.
  constexpr float kChest = 1.3f;
  return storeys->Clear({from_x, level + kChest, from_z},
                        {to_x, other + kChest, to_z}, 0.0f) >= 1.0f;
}

}  // namespace

WorldGround::WorldGround(std::span<const Terrain> tiles) : tiles_(tiles) {
  CHECK(!tiles.empty()) << "A ground needs a tile";
  if (!joined()) {
    return;
  }
  row_.reserve(tiles.size());
  for (const Terrain& tile : tiles) {
    CHECK(!tile.shape().join.empty() &&
          (row_.empty() || tile.middle().z - row_.back().middle.z == kTileSize))
        << "The tile around " << tile.middle().x << ", " << tile.middle().z
        << " needs a seam and " << kTileSize << " m to the one north of it";
    row_.push_back({.land = tile.shape().join.land, .middle = tile.middle()});
    highest_ = std::max(highest_, tile.shape().flight.ceiling);
  }
}

std::size_t WorldGround::IndexAt(float /*x*/, float z) const {
  std::size_t own = 0;
  while (own + 1 < tiles_.size() && z >= tiles_[own + 1].corner().z) {
    ++own;
  }
  return own;
}

const Terrain& WorldGround::Of(int land) const {
  if (!joined()) {
    return tiles_.front();
  }
  const auto tile = std::ranges::find(row_, land, &Tile::land);
  CHECK(tile != row_.end()) << "Land " << land << " has no tile";
  return tiles_[tile - row_.begin()];
}

Place WorldGround::middle() const {
  const Place north = tiles_.front().middle();
  const Place south = tiles_.back().middle();
  return {.x = north.x, .z = (north.z + south.z) / 2.0f};
}

float WorldGround::reach_z() const {
  return (tiles_.back().middle().z - tiles_.front().middle().z) / 2.0f +
         tiles_.front().edge();
}

Position WorldGround::Inside(Coordinate x, Coordinate z) const {
  const auto [middle_x, middle_z] = middle();
  return {.x = std::clamp(x, Coordinate(middle_x - reach_x()),
                          Coordinate(middle_x + reach_x())),
          .z = std::clamp(z, Coordinate(middle_z - reach_z()),
                          Coordinate(middle_z + reach_z()))};
}

std::optional<Position> WorldGround::WalkableBy(Position at,
                                                float reach) const {
  if (At(at).Walkable(at)) {
    return at;
  }
  // Meters between the places it tries.
  constexpr float kStep = 0.5f;
  const int steps = static_cast<int>(reach / kStep);
  std::optional<Position> closest;
  float least = reach;
  for (int down = -steps; down <= steps; ++down) {
    for (int right = -steps; right <= steps; ++right) {
      const float x = static_cast<float>(right) * kStep;
      const float z = static_cast<float>(down) * kStep;
      const float away = std::hypot(x, z);
      if (away > least || (closest && away == least)) {
        continue;
      }
      const Position to{
          .x = at.x.metres() + x, .z = at.z.metres() + z, .storey = at.storey};
      if (At(to).Walkable(to)) {
        closest = to;
        least = away;
      }
    }
  }
  return closest;
}

float WorldGround::CeilingAt(float x, float z) const {
  if (!joined()) {
    return tiles_.front().shape().flight.ceiling;
  }
  float ceiling = 0.0f;
  for (const LandShare& part : BlendAt(row_, {.x = x, .z = z})) {
    const float own = Of(part.land).shape().flight.ceiling;
    ceiling += part.share * (own > 0.0f ? own : -highest_);
  }
  return ceiling;
}

bool WorldGround::Meets(Position a, Position b) const {
  a = At(a).Within(a);
  b = At(b).Within(b);
  return !Terrain::Aloft(a) && !Terrain::Aloft(b) &&
         std::abs(a.height - b.height) <= Terrain::kSunk && Sees(a, b);
}

bool WorldGround::Sees(Position a, Position b) const {
  const Chest from{.tile = At(a), .at = a};
  const Chest to{.tile = At(b), .at = b};
  return Clear(from.tile.storeys(), from, to) &&
         (&from.tile == &to.tile || Clear(to.tile.storeys(), from, to));
}

}  // namespace nanommo
