#ifndef NANOMMO_SERVER_WORLD_BATTLES_H_
#define NANOMMO_SERVER_WORLD_BATTLES_H_

#include <cstdint>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "server/storage/redis.h"

namespace nanommo {

/// Campus Martius opened by an admin, out of its hours. Redis ends the call.
class Battles {
 public:
  explicit Battles(Redis& redis) : redis_(redis) {}

  /// In seconds since the epoch, or 0. `fights` is 0 without lobbies.
  absl::StatusOr<int64_t> Called(const std::string& world,
                                 int64_t* fights = nullptr);

  /// In seconds since the epoch, as scripts/campus.sh does.
  absl::Status Call(const std::string& world, int64_t closes,
                    int64_t fights = 0);

 private:
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_BATTLES_H_
