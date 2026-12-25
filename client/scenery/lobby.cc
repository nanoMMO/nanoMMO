#include "client/scenery/lobby.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include "client/scenery/castle/rotunda.h"
#include "server/world/field.h"

namespace nanommo {

namespace {

constexpr float kLift = 0.05f;
// The most that a column of the canyons rises over the rock.
constexpr float kColumns = 8.0f;
constexpr float kSunk = 0.5f;

}  // namespace

Lobby::Lobby(const campus::Campus& campus, const Terrain& terrain)
    : campus_(campus), built_(RoomOf(campus.lobby())) {
  const campus::Room& room = campus.lobby();
  float highest = std::numeric_limits<float>::lowest();
  float lowest = std::numeric_limits<float>::max();
  const int first = static_cast<int>(std::floor(-room.size() / Terrain::kCell));
  const int last = static_cast<int>(std::floor(room.size() / Terrain::kCell));
  for (int across = first; across <= last; ++across) {
    const float x = static_cast<float>(across) * Terrain::kCell;
    for (int along = first; along <= last; ++along) {
      const float z = static_cast<float>(along) * Terrain::kCell;
      if (Inside(x, z)) {
        highest = std::max(highest, terrain.Height(x, z));
        lowest = std::min(lowest, terrain.Height(x, z));
      }
    }
  }
  if (highest < lowest) {
    highest = terrain.Height(0.0f, 0.0f);
    lowest = highest;
  }
  if (const Canyons& canyons = terrain.shape().canyons; !canyons.empty()) {
    highest = std::max(highest, canyons.top) + kColumns;
  }
  floor_ = highest + kLift;
  bottom_ = lowest - kSunk;
}

bool Lobby::Inside(float x, float z) const {
  return !built_.walls.empty() &&
         std::ranges::all_of(built_.walls, [x, z](const Wall& wall) {
           const float middle_x = (wall.from.x + wall.to.x) / 2.0f;
           const float middle_z = (wall.from.z + wall.to.z) / 2.0f;
           return x * middle_x + z * middle_z <=
                  middle_x * middle_x + middle_z * middle_z;
         });
}

CastleModel Lobby::Model(const factions::Faction& faction) const {
  return RotundaOf(campus_, faction, floor_, bottom_);
}

std::vector<Bulk> Lobby::Bulks() const {
  constexpr float kThick = 3.0f;
  const campus::Room& room = campus_.lobby();
  const RotundaHeights heights = HeightsOf(room, floor_);
  std::vector<Bulk> bulks;
  for (const Wall& wall : built_.walls) {
    const float dx = wall.to.x - wall.from.x;
    const float dz = wall.to.z - wall.from.z;
    const float length = std::hypot(dx, dz);
    const float x = (wall.from.x + wall.to.x) / 2.0f;
    const float z = (wall.from.z + wall.to.z) / 2.0f;
    const float apothem = std::hypot(x, z);
    const Vector3 right{dx / length, 0.0f, dz / length};
    const float beyond = 1.0f + (kThick - wall.thickness / 2.0f) / apothem;
    bulks.push_back({.at = {beyond * x, floor_, beyond * z},
                     .right = right,
                     .half_x = length / 2.0f + kThick,
                     .half_z = kThick,
                     .low = bottom_,
                     .high = heights.crown});
    const float aisle = (apothem - room.ring()) / 2.0f;
    const float over = (apothem - aisle) / apothem;
    bulks.push_back({.at = {over * x, heights.eaves, over * z},
                     .right = right,
                     .half_x = length / 2.0f,
                     .half_z = aisle,
                     .low = heights.eaves,
                     .high = heights.crown});
  }
  return bulks;
}

}  // namespace nanommo
