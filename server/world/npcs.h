#ifndef NANOMMO_SERVER_WORLD_NPCS_H_
#define NANOMMO_SERVER_WORLD_NPCS_H_

#include "common/content/npcs.h"
#include "server/world/world.h"

namespace nanommo {

/// Meters from the center of the land, and radians.
struct NpcPlace {
  float x = 0.0f;
  float z = 0.0f;
  float yaw = 0.0f;
  int storey = 0;
};

/// Positions at a gate move with the town wall.
NpcPlace PlaceOf(const Terrain& terrain, const npcs::Spawn& spawn);

/// index is into Lands().
void LightFires(World& land, int index, const world::World& world);

/// index is into Lands().
void SpawnNpcs(World& land, int index, const NpcTable& table);

/// After the monsters and the NPCs, whose homes stay clear of the corrupted
/// ground.
void SetBlights(World& land, int index, const Content& content);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_NPCS_H_
