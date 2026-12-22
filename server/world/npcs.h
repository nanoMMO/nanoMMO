#ifndef NANOMMO_SERVER_WORLD_NPCS_H_
#define NANOMMO_SERVER_WORLD_NPCS_H_

#include "common/content/npcs.h"
#include "server/world/world.h"

namespace nanommo {

/// In meters from the middle of the land, and radians.
struct NpcPlace {
  float x = 0.0f;
  float z = 0.0f;
  float yaw = 0.0f;
  int storey = 0;
};

/// One at a way in moves with the town's wall.
NpcPlace PlaceOf(const Terrain& terrain, const npcs::Spawn& spawn);

/// The index is the land's place in Lands().
void LightFires(World& land, int index, const world::World& world);

/// The index is the land's place in Lands().
void SpawnNpcs(World& land, int index, const NpcTable& table);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_NPCS_H_
