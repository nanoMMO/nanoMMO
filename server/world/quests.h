#ifndef NANOMMO_SERVER_WORLD_QUESTS_H_
#define NANOMMO_SERVER_WORLD_QUESTS_H_

#include <cstdint>

#include "absl/status/status.h"

#include "server/world/scene.h"
#include "server/world/townsfolk.h"

namespace nanommo {

/// The quests of the players, from an NPC that gives one to the prizes. A
/// Player has the progress.
class Quests {
 public:
  Quests(Scene& scene, const Townsfolk& townsfolk)
      : scene_(scene), townsfolk_(townsfolk) {}

  /// Gives the quests with `starts`, each once per character.
  void GiveStarting(uint32_t id, Player& player);

  absl::Status Take(uint32_t id, uint32_t npc, uint32_t quest);

  /// Counts the NPC as met. Fails for a person already met or of a later stage.
  absl::Status Hear(uint32_t id, uint32_t npc, uint32_t quest);

  absl::Status TurnIn(uint32_t id, uint32_t npc, uint32_t quest);

  /// NotFound if the player isn't on it.
  absl::Status GiveUp(uint32_t id, uint32_t quest);

  /// Counts a kill for the quests that ask for it.
  void Count(uint32_t id, Player& player, const Monster& monster);

 private:
  Scene& scene_;
  const Townsfolk& townsfolk_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_QUESTS_H_
