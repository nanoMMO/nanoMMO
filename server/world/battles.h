#ifndef NANOMMO_SERVER_WORLD_BATTLES_H_
#define NANOMMO_SERVER_WORLD_BATTLES_H_

#include <cstdint>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "server/storage/redis.h"

namespace nanommo {

/// Manual openings of Campus Martius, kept in Redis until the closing time.
class Battles {
 public:
  explicit Battles(Redis& redis) : redis_(redis) {}

  /// Closing time in Unix seconds, 0 without a call. *fights is 0 without
  /// lobbies.
  absl::StatusOr<int64_t> Called(const std::string& world,
                                 int64_t* fights = nullptr);

  /// Times in Unix seconds. scripts/campus.sh writes the same key.
  absl::Status Call(const std::string& world, int64_t closes,
                    int64_t fights = 0);

 private:
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_BATTLES_H_
