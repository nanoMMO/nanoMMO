#include "common/content/sky_islands.h"

#include <cmath>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/strings/str_cat.h"

#include "common/content/castle.h"
#include "common/content/world.pb.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace nanommo {

namespace {

// Meters. Room under the lowest tip, above most hills of a land.
constexpr float kClear = 24.0f;
// Half the side of a land, without a strip at its edge.
constexpr float kWithin = 240.0f;
// Two grid cells, since the islands of a land share one height field.
constexpr float kApart = 4.0f;
// From the level circle to the edge.
constexpr float kRim = 3.0f;
// A stream narrower than this falls between the corners of the grid.
constexpr float kNarrowest = 2.5f;
// Width of an island over the width of its falls.
constexpr float kOverFall = 5.0f;

SkyIsland Shaped(const world::SkyIsland& given) {
  SkyIsland island{.x = given.x(),
                   .z = given.z(),
                   .height = given.height(),
                   .across = given.across(),
                   .wide = given.has_wide() ? given.wide() : 1.0f,
                   .facing = given.facing() / 360.0f,
                   .deep = given.deep(),
                   .ragged = given.ragged(),
                   .hills = given.hills(),
                   .open = given.open(),
                   .trees = given.trees(),
                   .rocks = given.rocks(),
                   .bob = given.bob(),
                   .seed = given.seed(),
                   .falls = {}};
  for (const world::SkyFall& fall : given.falls()) {
    island.falls.push_back(
        {.facing = fall.facing() / 360.0f, .width = fall.width()});
  }
  return island;
}

absl::Status Check(const SkyIsland& island, const std::string& where) {
  const auto refuse = [&where](const auto&... why) {
    return absl::InvalidArgumentError(absl::StrCat(where, why...));
  };
  if (island.across <= 0.0f || island.deep <= 0.0f) {
    return refuse(", which needs an across and a deep above 0");
  }
  if (island.wide <= 0.0f || island.wide > 1.0f) {
    return refuse(" with a wide of ", island.wide,
                  ", which is a share of its length above 0 and up to 1");
  }
  if (island.ragged >= 1.0f) {
    return refuse(" with a ragged of ", island.ragged,
                  ", which is a share below 1");
  }
  if (island.trees > 1.0f || island.rocks > 1.0f) {
    return refuse(" with trees or rocks above 1, which are shares");
  }
  if (island.height - island.deep < kClear) {
    return refuse(", whose tip is ", island.height - island.deep,
                  " m over the sea, which needs to be ", kClear, " or more");
  }
  const float narrow = 0.5f * island.across * island.wide;
  if (island.open > 0.0f &&
      0.5f * island.open + kRim > narrow * (1.0f - island.ragged)) {
    return refuse(", whose level circle of ", island.open,
                  " m comes too close to its edge");
  }
  if (std::abs(island.x) + island.reach() > kWithin ||
      std::abs(island.z) + island.reach() > kWithin) {
    return refuse(", which reaches past the edge of the land");
  }
  if (island.bob > 0.0f && !island.falls.empty()) {
    return refuse(" with a bob, which its falls can't follow");
  }
  for (const SkyIsland::Fall& fall : island.falls) {
    if (fall.width < kNarrowest) {
      return refuse(" with a fall ", fall.width, " m wide, which needs to be ",
                    kNarrowest, " or more");
    }
    if (kOverFall * fall.width > 2.0f * narrow) {
      return refuse(", which is too small for a fall ", fall.width, " m wide");
    }
  }
  return absl::OkStatus();
}

}  // namespace

std::vector<SkyIsland> SkyIslandsOf(const world::Land& land) {
  std::vector<SkyIsland> islands;
  for (const world::SkyIsland& given : land.sky_islands()) {
    islands.push_back(Shaped(given));
  }
  return islands;
}

absl::Status CheckSkyIslands(const world::Land& land) {
  const std::vector<SkyIsland> islands = SkyIslandsOf(land);
  for (std::size_t k = 0; k < islands.size(); ++k) {
    const SkyIsland& island = islands[k];
    const std::string where = absl::StrCat(land.name(), " has a sky island at ",
                                           island.x, ", ", island.z);
    if (const absl::Status checked = Check(island, where); !checked.ok()) {
      return checked;
    }
    if (land.has_castle()) {
      const Storeys castle({PlanOf(land.castle()).walk});
      const float reach = island.reach();
      if (castle.Near(island.x - reach, island.z - reach, island.x + reach,
                      island.z + reach, 0.0f)) {
        return absl::InvalidArgumentError(absl::StrCat(
            where, ", which hangs over the castle, whose storeys it shares"));
      }
    }
    for (std::size_t other = 0; other < k; ++other) {
      const SkyIsland& near = islands[other];
      if (std::hypot(near.x - island.x, near.z - island.z) <
          near.reach() + island.reach() + kApart) {
        return absl::InvalidArgumentError(
            absl::StrCat(where, ", which can reach over or under the one at ",
                         near.x, ", ", near.z));
      }
    }
  }
  return absl::OkStatus();
}

}  // namespace nanommo
