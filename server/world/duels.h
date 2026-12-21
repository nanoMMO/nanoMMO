#ifndef NANOMMO_SERVER_WORLD_DUELS_H_
#define NANOMMO_SERVER_WORLD_DUELS_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

#include "common/terrain/coordinate.h"
#include "common/terrain/lands.h"

namespace nanommo {

/// The duels in one copy of a land. A player is in one at a time, from the ask.
class Duels {
 public:
  /// In meters.
  static constexpr float kReach = 10.0f;

  static constexpr std::chrono::seconds kAskTime{30};

  static constexpr std::chrono::seconds kCountdown{3};

  /// In meters, how far from the flag a duellist can go before they lose.
  static constexpr float kFlagReach = 25.0f;

  enum class State { kAsked, kCountdown, kFighting };

  struct Duel {
    uint32_t challenger = 0;
    uint32_t challenged = 0;
    State state = State::kAsked;
    /// How long the ask has left, and then the countdown.
    std::chrono::nanoseconds left = kAskTime;
    Position flag;

    uint32_t Against(uint32_t id) const {
      return id == challenger ? challenged : challenger;
    }
  };

  void Ask(uint32_t id, uint32_t other);

  uint32_t Accept(uint32_t id, Position flag);

  const Duel* Of(uint32_t id) const;

  uint32_t Opponent(uint32_t id) const;

  /// However far it's got. Returns who it was with, or 0.
  uint32_t End(uint32_t id);

  /// Returns the asks that ran out.
  std::vector<Duel> Step(std::chrono::nanoseconds time);

  const std::map<uint32_t, Duel>& all() const { return duels_; }

  /// Hands over the players whose duel has changed since the last call.
  std::set<uint32_t> TakeNews();

 private:
  std::map<uint32_t, Duel> duels_;
  std::map<uint32_t, uint32_t> challengers_;
  std::set<uint32_t> news_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_DUELS_H_
