#ifndef NANOMMO_SERVER_WORLD_HISTORY_H_
#define NANOMMO_SERVER_WORLD_HISTORY_H_

#include <chrono>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>

#include "common/terrain/coordinate.h"

namespace nanommo {

/// A place per tick, to check a blow against where its target was drawn.
class History {
 public:
  /// A second, which is more than a blow goes back.
  static constexpr std::chrono::seconds kKept{1};

  /// Times go up. Places more than kKept before it are dropped.
  void Record(uint32_t id, std::chrono::nanoseconds time, Position place);

  /// Between the two nearest places, or the oldest or newest one past the ends.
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
