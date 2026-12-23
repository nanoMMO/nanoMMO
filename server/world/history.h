#ifndef NANOMMO_SERVER_WORLD_HISTORY_H_
#define NANOMMO_SERVER_WORLD_HISTORY_H_

#include <chrono>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>

#include "common/terrain/coordinate.h"

namespace nanommo {

/// Lag compensation. Keeps the recent positions of all players, to check a hit
/// at the position the attacker's client showed for the target.
///
/// ```
///  client                      server
///  interpolates others         World::Step() --Record(id, clock_, At())--+
///  in the past                                                           |
///    |                                                                   v
///    +--Input.drawn, us--> Inputs::Apply()                           History
///                            behind = now - drawn, 200 ms at most        |
///                            World::SetBehind()                          |
///                              |                                         |
///                              v                                         |
///                          World::Seen(other) <--At(other, clock_ - behind)
///                              |
///                              v
///                          Target() and Land() check reach and arc
/// ```
class History {
 public:
  /// Longer than the largest rewind, Inputs::kMostRewind.
  static constexpr std::chrono::seconds kKept{1};

  /// Times must ascend. Drops positions older than kKept.
  void Record(uint32_t id, std::chrono::nanoseconds time, Position place);

  /// Interpolated between ticks, clamped at the ends. nullopt for unknown ids.
  std::optional<Position> At(uint32_t id, std::chrono::nanoseconds time) const;

  void Leave(uint32_t id);

 private:
  struct Moment {
    std::chrono::nanoseconds time{0};
    Position place;
  };
  std::map<uint32_t, std::deque<Moment>> moments_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_HISTORY_H_
