#ifndef NANOMMO_COMMON_PROTOCOL_DROPS_H_
#define NANOMMO_COMMON_PROTOCOL_DROPS_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <vector>

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Time during which only who earned a drop can take it.
inline constexpr std::chrono::seconds kOwnersTime{60};

/// Lifetime of what a monster dropped.
inline constexpr std::chrono::minutes kLootTime{3};

/// Meters. Reach of ItemAction.pick_up_all.
inline constexpr float kGatherReach = 3.0f;

/// Meters. Below kGatherReach, for a player who still moves on the server.
inline constexpr float kPromptReach = 2.5f;

struct SeenDrop {
  protocol::GroundItem item;
  std::chrono::steady_clock::time_point fell;
};

/// The drops around a client, from the World.drops messages.
class SeenDrops {
 public:
  using Clock = std::chrono::steady_clock;

  struct Taken {
    SeenDrop drop;
    uint32_t taker = 0;
  };

  void Take(const protocol::Drops& news, Clock::time_point now);

  const std::map<uint32_t, SeenDrop>& all() const { return drops_; }

  /// Oldest first. Clears the queue.
  std::vector<Taken> TakeTaken();

 private:
  std::map<uint32_t, SeenDrop> drops_;
  std::vector<Taken> taken_;
};

/// Whether the player may take it, by its owner alone.
bool MayTake(const SeenDrop& drop, uint32_t player,
             SeenDrops::Clock::time_point now);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_DROPS_H_
