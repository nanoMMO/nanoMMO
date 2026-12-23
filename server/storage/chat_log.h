#ifndef NANOMMO_SERVER_STORAGE_CHAT_LOG_H_
#define NANOMMO_SERVER_STORAGE_CHAT_LOG_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "common/protocol/nanommo.pb.h"
#include "server/storage/redis.h"

namespace nanommo {

/// Recent chat in Redis lists, newest first, shared by a world's instances.
class ChatLog {
 public:
  /// Lines per world and per guild.
  static constexpr std::size_t kKept = 50;
  /// Seconds.
  static constexpr int64_t kWhispersWait = 24 * 60 * 60;

  explicit ChatLog(Redis& redis) : redis_(redis) {}

  /// guild 0 is the world chat.
  absl::Status Keep(const std::string& world, const protocol::Chat& line,
                    uint32_t guild = 0);

  /// Oldest first.
  absl::StatusOr<std::vector<protocol::Chat>> Earlier(const std::string& world,
                                                      uint32_t guild = 0);

  /// Queues a whisper for an offline player. Each one renews the TTL.
  absl::Status Wait(const std::string& world, const std::string& name,
                    const protocol::Chat& line);

  /// Oldest first. Removes them from the list.
  absl::StatusOr<std::vector<protocol::Chat>> TakeWaiting(
      const std::string& world, const std::string& name);

 private:
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_STORAGE_CHAT_LOG_H_
