#include "client/scenery/territory.h"

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <optional>
#include <span>
#include <vector>

namespace nanommo {

namespace {

using Side = float Territory::*;

// The first line between the tiles that cuts none of them. Sorts `tiles` along
// it, with those before the line in front, whose number it returns too.
struct Cut {
  float at = 0.0f;
  std::size_t before = 0;
};

std::optional<Cut> CutBetween(std::span<const Territory> all,
                              std::span<std::size_t> tiles, Side from,
                              Side to) {
  std::ranges::sort(tiles, {},
                    [&](std::size_t tile) { return all[tile].*from; });
  float reached = all[tiles.front()].*to;
  for (std::size_t k = 1; k < tiles.size(); ++k) {
    const float next = all[tiles[k]].*from;
    if (next >= reached) {
      return Cut{.at = std::midpoint(reached, next), .before = k};
    }
    reached = std::max(reached, all[tiles[k]].*to);
  }
  return std::nullopt;
}

void Divide(std::span<const Territory> all, std::span<std::size_t> tiles,
            const Territory& whole, std::vector<Territory>& divided) {
  if (tiles.size() == 1) {
    divided[tiles.front()] = whole;
    return;
  }
  Side from = &Territory::north;
  Side to = &Territory::south;
  std::optional<Cut> cut = CutBetween(all, tiles, from, to);
  if (!cut) {
    from = &Territory::west;
    to = &Territory::east;
    cut = CutBetween(all, tiles, from, to);
  }
  if (!cut) {
    // Tiles that overlap. The first has it all.
    for (const std::size_t tile : tiles) {
      divided[tile] = {
          .west = 0.0f, .north = 0.0f, .east = 0.0f, .south = 0.0f};
    }
    divided[tiles.front()] = whole;
    return;
  }
  Territory before = whole;
  Territory after = whole;
  before.*to = cut->at;
  after.*from = cut->at;
  Divide(all, tiles.first(cut->before), before, divided);
  Divide(all, tiles.subspan(cut->before), after, divided);
}

}  // namespace

Territory SquareOf(const Terrain& terrain) {
  const Place corner = terrain.corner();
  const float across = 2.0f * terrain.half_size();
  return {.west = corner.x,
          .north = corner.z,
          .east = corner.x + across,
          .south = corner.z + across};
}

std::vector<Territory> Divide(std::span<const Territory> tiles) {
  std::vector<Territory> divided(tiles.size());
  std::vector<std::size_t> order(tiles.size());
  std::iota(order.begin(), order.end(), std::size_t{0});
  if (!tiles.empty()) {
    Divide(tiles, order, Territory{}, divided);
  }
  return divided;
}

}  // namespace nanommo
