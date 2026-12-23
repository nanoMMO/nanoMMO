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

/// Duels in one copy of a land. A player has at most one, requests included.
class Duels {
 public:
  /// Meters.
  static constexpr float kReach = 10.0f;

  static constexpr std::chrono::seconds kAskTime{30};

  static constexpr std::chrono::seconds kCountdown{3};

  /// Meters from the flag. Going further loses the duel.
  static constexpr float kFlagReach = 25.0f;

  enum class State { kAsked, kCountdown, kFighting };

  struct Duel {
    uint32_t challenger = 0;
    uint32_t challenged = 0;
    State state = State::kAsked;
    /// Time left on the request, then on the countdown.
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

  /// Ends the duel in any state. Returns the opponent's id, or 0.
  uint32_t End(uint32_t id);

  /// Returns the requests that expired.
  std::vector<Duel> Step(std::chrono::nanoseconds time);

  const std::map<uint32_t, Duel>& all() const { return duels_; }

  /// Returns and clears the players whose duel changed.
  std::set<uint32_t> TakeNews();

 private:
  std::map<uint32_t, Duel> duels_;
  std::map<uint32_t, uint32_t> challengers_;
  std::set<uint32_t> news_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_DUELS_H_
