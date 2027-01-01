#ifndef NANOMMO_SERVER_WORLD_TOWNSFOLK_H_
#define NANOMMO_SERVER_WORLD_TOWNSFOLK_H_

#include <chrono>
#include <cstdint>
#include <map>

#include "absl/status/status.h"

#include "common/content/factions.h"
#include "server/world/scene.h"
#include "server/world/units.h"

namespace nanommo {

/// The NPCs of a World, with their rounds, lessons and wares, and the heralds
/// of the factions.
class Townsfolk {
 public:
  /// An NPC goes on this long after the last input that attends to it.
  static constexpr std::chrono::seconds kStays{4};

  explicit Townsfolk(Scene& scene) : scene_(scene) {}

  uint32_t Spawn(Npc npc);

  /// Stops an NPC in reach for kStays, and turns it to the player. The first
  /// of several players keeps it.
  void Attend(uint32_t id, uint32_t npc);

  /// Id of the nearest NPC with the body of an animal in kStrokeReach, or 0.
  uint32_t AnimalBeside(const Player& player) const;

  absl::Status Learn(uint32_t id, uint32_t npc, uint32_t skill);

  /// All of `count` or none. More than a stack counts as one.
  absl::Status Buy(uint32_t id, uint32_t npc, uint32_t item,
                   uint32_t count = 1);

  absl::Status Enlist(uint32_t id, uint32_t npc);
  void Swear(uint32_t id, const factions::Faction& faction);

  /// Whether the herald sends the player to Campus Martius.
  absl::Status MayMarch(uint32_t id, uint32_t npc) const;

  void Step(std::chrono::nanoseconds time);

  const std::map<uint32_t, Npc>& all() const { return npcs_; }

  /// Whether an NPC went from one cell of the interest grid to another in the
  /// last step.
  bool crossed() const { return crossed_; }

 private:
  Scene& scene_;
  std::map<uint32_t, Npc> npcs_;
  uint32_t next_ = 1;
  bool crossed_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_TOWNSFOLK_H_
