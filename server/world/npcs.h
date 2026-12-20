#ifndef NANOMMO_SERVER_WORLD_NPCS_H_
#define NANOMMO_SERVER_WORLD_NPCS_H_

#include "common/content/npcs.h"
#include "server/world/world.h"

namespace nanommo {

/// Where an NPC stands, in metres from the middle of its land, and which way
/// it faces, in radians.
struct NpcPlace {
  float x = 0.0f;
  float z = 0.0f;
  float yaw = 0.0f;
};

/// Where a spawn stands on the land's terrain, which moves one at a way in
/// with the town's wall.
NpcPlace PlaceOf(const Terrain& terrain, const npcs::Spawn& spawn);

/// Lights the town's campfires in the land, those on walkable ground, as the
/// client draws them, which burn players who walk into them. The index is the
/// land's place in Lands().
void LightFires(World& land, int index, const world::World& world);

/// Spawns the land's NPCs from the table, where the ground is walkable. The
/// index is the land's place in Lands().
void SpawnNpcs(World& land, int index, const NpcTable& table);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_NPCS_H_
