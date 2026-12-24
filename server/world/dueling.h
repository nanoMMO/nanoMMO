#ifndef NANOMMO_SERVER_WORLD_DUELING_H_
#define NANOMMO_SERVER_WORLD_DUELING_H_

#include <chrono>
#include <cstdint>
#include <set>
#include <string_view>

#include "absl/status/status.h"

#include "common/protocol/nanommo.pb.h"
#include "server/world/duels.h"
#include "server/world/scene.h"

namespace nanommo {

/// Duels between the players of a World. Duels has their states.
class Dueling {
 public:
  explicit Dueling(Scene& scene) : scene_(scene) {}

  /// Asks a player by name, or accepts if they asked first.
  absl::Status Ask(uint32_t id, std::string_view name);

  absl::Status Answer(uint32_t id, bool yes);

  /// Loses a duel that has begun, and withdraws a request.
  absl::Status GiveUp(uint32_t id);

  /// Ends the duel without a winner. Returns the opponent's id, or 0.
  uint32_t CallOff(uint32_t id) { return duels_.End(id); }

  void Lose(uint32_t id);

  /// Calls the duel off for a player who leaves.
  void Leave(uint32_t id);

  /// Expires requests and countdowns, and checks the distance to the flag.
  void Step(std::chrono::nanoseconds time);

  protocol::Duel Of(uint32_t id) const;
  /// From the countdown on.
  bool Begun(uint32_t id) const;
  uint32_t Opponent(uint32_t id) const { return duels_.Opponent(id); }

  std::set<uint32_t> TakeNews() { return duels_.TakeNews(); }

 private:
  Scene& scene_;
  Duels duels_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_DUELING_H_
