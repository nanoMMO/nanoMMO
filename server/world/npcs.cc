#include "server/world/npcs.h"

#include <cmath>
#include <cstdint>
#include <map>
#include <numbers>
#include <utility>
#include <vector>

#include "absl/log/log.h"

#include "common/terrain/lands.h"
#include "server/world/strolls.h"

namespace nanommo {

NpcPlace PlaceOf(const Terrain& terrain, const npcs::Spawn& spawn) {
  if (spawn.way() == npcs::Spawn::NONE) {
    const Place at = terrain.InWorld({.x = spawn.x(), .z = spawn.z()});
    return {.x = at.x, .z = at.z, .yaw = spawn.yaw(), .storey = spawn.storey()};
  }
  // Same orientation as the buildings at a gate, facing out.
  const int way = static_cast<int>(spawn.way()) - 1;
  const float turn = std::numbers::pi_v<float> / 2.0f * static_cast<float>(way);
  const Place wall = terrain.WayIn(way);
  return {.x = wall.x + spawn.x() * std::cos(turn) + spawn.z() * std::sin(turn),
          .z = wall.z + spawn.x() * std::sin(turn) - spawn.z() * std::cos(turn),
          .yaw = std::numbers::pi_v<float> - turn + spawn.yaw()};
}

void LightFires(World& land, int index, const world::World& world) {
  std::vector<Position> fires;
  if (index < world.lands_size()) {
    for (const world::Place& fire : world.lands(index).town().campfires()) {
      const Place at = land.terrain().InWorld({.x = fire.x(), .z = fire.z()});
      if (land.terrain().Walkable(at.x, at.z)) {
        fires.push_back(PositionOf(at));
      }
    }
  }
  land.SetFires(std::move(fires));
}

void SetBlights(World& land, int index, const Content& content) {
  const corruption::Ground* ground =
      index < content.world.lands_size()
          ? GroundOf(content.corruption, content.world.lands(index).name())
          : nullptr;
  if (ground == nullptr) {
    land.SetBlights({});
    return;
  }
  const float spawns = ground->clear().spawns();
  const Place middle = land.terrain().middle();
  std::vector<Blights::Circle> clear = {{.middle = middle, .reach = spawns}};
  for (const Gate& gate : Gates()) {
    if (gate.land == index) {
      clear.push_back({.middle = gate.place, .reach = ground->clear().gates()});
    }
  }
  for (const auto& [id, monster] : land.monsters()) {
    clear.push_back(
        {.middle = {.x = monster.home_x.metres(), .z = monster.home_z.metres()},
         .reach = spawns});
  }
  for (const auto& [id, npc] : land.townsfolk().all()) {
    clear.push_back({.middle = {.x = npc.x.metres(), .z = npc.z.metres()},
                     .reach = spawns});
  }
  land.SetBlights(Blights(*ground, LandAt(LandOf(content.world, index), middle),
                          std::move(clear)));
}

void SpawnNpcs(World& land, int index, const NpcTable& table) {
  for (const npcs::Spawn& spawn : table.spawns) {
    if (LandNamed(spawn.land()) != index) {
      continue;
    }
    const npcs::Kind& kind = table.kinds.at(spawn.kind());
    const NpcPlace place = PlaceOf(land.terrain(), spawn);
    // Another terrain seed can put water or a tree at the position.
    if (!land.terrain().Walkable(
            {.x = place.x, .z = place.z, .storey = place.storey})) {
      LOG(ERROR) << "no " << kind.name() << " at " << place.x << ", " << place.z
                 << ": the ground isn't walkable there";
      continue;
    }
    std::vector<Corner> round;
    if (spawn.has_route() && land.paths() != nullptr) {
      absl::StatusOr<std::vector<Corner>> found =
          RoundOf(spawn, land.terrain(), *land.paths());
      if (found.ok()) {
        round = *std::move(found);
      } else {
        LOG(WARNING) << "the " << kind.name() << " at " << place.x << ", "
                     << place.z << " stays there: " << found.status().message();
      }
    }
    std::map<uint32_t, uint32_t> sells;
    for (const npcs::Ware& ware : kind.sells()) {
      sells[ware.item()] = ware.price();
    }
    land.Spawn(
        Npc{.name = kind.name(),
            .kind = kind.id(),
            .x = place.x,
            .z = place.z,
            .storey = place.storey,
            .yaw = place.yaw,
            .talks = kind.talks(),
            .teaches = {kind.teaches().begin(), kind.teaches().end()},
            .sells = std::move(sells),
            .pace = spawn.route().pace() > 0.0f ? spawn.route().pace() : kPace,
            .round = std::move(round),
            .rest = std::chrono::milliseconds(spawn.route().rest_ms()),
            .heading = place.yaw});
  }
}

}  // namespace nanommo
