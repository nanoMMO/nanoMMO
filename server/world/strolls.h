#ifndef NANOMMO_SERVER_WORLD_STROLLS_H_
#define NANOMMO_SERVER_WORLD_STROLLS_H_

#include <chrono>
#include <random>
#include <vector>

#include "absl/status/statusor.h"

#include "common/content/npcs.h"
#include "common/terrain/ground.h"
#include "common/terrain/paths.h"
#include "server/world/world.h"

namespace nanommo {

/// Corners of the way from the place of an NPC through the stops of the route
/// and back. A stop with a tree or a stone on it moves beside it. Fails for a
/// stop that no path reaches.
absl::StatusOr<std::vector<Corner>> RoundOf(const npcs::Spawn& spawn,
                                            const WorldGround& ground,
                                            Paths& paths);

/// One tick of an NPC. `with` is the player with the id Npc::with, or nullptr.
///
/// ```
///            rest is over               corner with a rest
///   stands ---------------> walks ----------------------> stands
///      \                      /
///       +-- World::Attend() -+
///       v
///   faces the player, until Npc::stays runs out or the player walks away
/// ```
void Stroll(Npc& npc, const Player* with, std::chrono::nanoseconds time,
            std::mt19937& random);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_STROLLS_H_
