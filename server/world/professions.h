#ifndef NANOMMO_SERVER_WORLD_PROFESSIONS_H_
#define NANOMMO_SERVER_WORLD_PROFESSIONS_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "common/content/resources.h"
#include "server/world/harvested.h"
#include "server/world/inventory.h"
#include "server/world/scene.h"
#include "server/world/trading.h"

namespace nanommo {

/// Crafting, fishing and harvests. They take time while the player does nothing
/// else, and train a profession.
///
/// ```
///   Harvest(node) --> Pose --> swing ends --> Pose --> ... --> last swing ends
///                       |                                             |
///              moves, skill, blow: Interrupt()        yields to the bag, node
///                                                     into Harvested until the
///                                                     regrows_seconds are over
/// ```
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

  /// By the id of a ResourceNode, within kGatherReach.
  absl::Status Harvest(uint32_t id, uint32_t node);

  Harvested& harvested() { return harvested_; }
  const Harvested& harvested() const { return harvested_; }

  /// Brings back the nodes whose time is over.
  void Regrow() { harvested_.Step(scene_.clock()); }

  /// For a player who stands still.
  void Step(uint32_t id, Player& player, std::chrono::nanoseconds time);

 private:
  void Make(uint32_t id, Player& player, std::chrono::nanoseconds time);
  void Fish(uint32_t id, Player& player, std::chrono::nanoseconds time);
  /// Between two swings, and after the last.
  void Swing(uint32_t id, Player& player);
  void Reap(uint32_t id, Player& player, const ResourceNode& node);
  /// On all tiles of joined lands. `land` is that of a ground with one.
  std::optional<ResourceNode> NodeOf(int land, uint32_t node);
  /// The bag with the ingredients taken and the output in it.
  absl::StatusOr<Inventory> Made(uint32_t id, const Player& player,
                                 const recipes::Recipe& recipe);
  void Train(uint32_t id, Player& player, recipes::Profession profession,
             uint32_t experience);

  Scene& scene_;
  const Trading& trading_;
  Harvested harvested_;
  /// By land, made on the first harvest there.
  std::map<int, ResourceNodes> nodes_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_PROFESSIONS_H_
