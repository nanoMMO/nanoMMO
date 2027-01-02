#ifndef NANOMMO_SERVER_WORLD_AUDIENCE_H_
#define NANOMMO_SERVER_WORLD_AUDIENCE_H_

#include <chrono>
#include <cstdint>

#include "absl/status/status.h"

#include "server/world/scene.h"
#include "server/world/units.h"

namespace nanommo {

/// Players who watch a cinematic, which plays on their client alone. Monsters
/// don't see them until it is over or they move, and nothing hurts them.
///
/// ```
///   Start() --> Shelter.left = the length --> Step() --> 0
///                                      |
///                                      +-- moves, attacks, Leave() --> 0
/// ```
class Audience {
 public:
  /// In which the last inputs from before it may still move the player.
  static constexpr std::chrono::milliseconds kSettles{800};

  /// Added to the length of a cinematic, for the fades.
  static constexpr std::chrono::seconds kFades{3};

  explicit Audience(Scene& scene) : scene_(scene) {}

  /// Marks a cinematic as watched, and shelters the player unless they fight.
  /// NotFound for one that doesn't start for them here, see StartsFor().
  absl::Status Start(uint32_t id, uint32_t cinematic, bool fights);

  void Leave(uint32_t id);

  static void Step(Player& player, std::chrono::nanoseconds time);

 private:
  Scene& scene_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_AUDIENCE_H_
