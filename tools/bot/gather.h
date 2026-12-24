#ifndef NANOMMO_TOOLS_BOT_GATHER_H_
#define NANOMMO_TOOLS_BOT_GATHER_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <set>

#include "common/protocol/drops.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Picks up what the bot earned. Leaves out what others earned or threw away.
class Gathering {
 public:
  using Clock = SeenDrops::Clock;

  void Take(const protocol::Drops& news, Clock::time_point now);

  /// Whether to ask for all in reach, at most once per second.
  bool Reaches(uint32_t you, Position at, Clock::time_point now);

  /// The nearest one out of reach, once per drop, since the bag can be full.
  std::optional<Place> Next(uint32_t you, Position at);

  /// Id of a drop of that item in reach, whoever threw it away, or 0.
  uint32_t Lying(uint32_t item, Position at) const;

 private:
  SeenDrops drops_;
  std::set<uint32_t> visited_;
  std::optional<Clock::time_point> asked_;
};

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_GATHER_H_
