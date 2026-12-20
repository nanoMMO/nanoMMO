#ifndef NANOMMO_SERVER_WORLD_BATTLES_H_
#define NANOMMO_SERVER_WORLD_BATTLES_H_

#include <cstdint>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "server/storage/redis.h"

namespace nanommo {

/// When an admin has called each world's Campus Martius open until, out of its
/// hours, in Redis, which runs the call out by itself.
class Battles {
 public:
  explicit Battles(Redis& redis) : redis_(redis) {}

  /// When the world's Campus Martius is called open until, in seconds since
  /// the epoch, or 0 when nobody's called it, and into `fights`, when the
  /// call's fight starts after its lobbies, or 0 for a call without them.
  absl::StatusOr<int64_t> Called(const std::string& world,
                                 int64_t* fights = nullptr);

  /// Calls the world's Campus Martius open until closes, in seconds since the
  /// epoch, as scripts/campus.sh does, with lobbies until `fights`, or none
  /// for 0.
  absl::Status Call(const std::string& world, int64_t closes,
                    int64_t fights = 0);

 private:
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_BATTLES_H_
