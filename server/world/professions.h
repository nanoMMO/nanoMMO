#ifndef NANOMMO_SERVER_WORLD_PROFESSIONS_H_
#define NANOMMO_SERVER_WORLD_PROFESSIONS_H_

#include <chrono>
#include <cstdint>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "server/world/inventory.h"
#include "server/world/scene.h"
#include "server/world/trading.h"

namespace nanommo {

/// Crafting and fishing. Both take time while the player does nothing else, and
/// train a profession.
class Professions {
 public:
  /// The upper bound shrinks from kLatestBite with the fishing level.
  static constexpr std::chrono::milliseconds kSoonestBite{3000};
  static constexpr std::chrono::milliseconds kLatestBite{15000};
  static constexpr std::chrono::milliseconds kReelTime{3000};

  Professions(Scene& scene, const Trading& trading)
      : scene_(scene), trading_(trading) {}

  absl::Status Craft(uint32_t id, uint32_t recipe);
  void StopCrafting(uint32_t id);

  absl::Status Cast(uint32_t id, Position at);
  absl::Status Reel(uint32_t id);

  /// For a player who stands still.
  void Step(uint32_t id, Player& player, std::chrono::nanoseconds time);

 private:
  void Make(uint32_t id, Player& player, std::chrono::nanoseconds time);
  void Fish(uint32_t id, Player& player, std::chrono::nanoseconds time);
  /// The bag with the ingredients taken and the output in it.
  absl::StatusOr<Inventory> Made(uint32_t id, const Player& player,
                                 const recipes::Recipe& recipe);
  void Train(uint32_t id, Player& player, recipes::Profession profession,
             uint32_t experience);

  Scene& scene_;
  const Trading& trading_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_PROFESSIONS_H_
