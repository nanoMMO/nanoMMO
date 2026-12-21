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

/// In Redis lists, newest first, which the world's instances share.
class ChatLog {
 public:
  /// Lines kept for the world, and for each guild.
  static constexpr std::size_t kKept = 50;
  /// In seconds.
  static constexpr int64_t kWhispersWait = 24 * 60 * 60;

  explicit ChatLog(Redis& redis) : redis_(redis) {}

  /// A guild of 0 is the world's chat.
  absl::Status Keep(const std::string& world, const protocol::Chat& line,
                    uint32_t guild = 0);

  /// The oldest first.
  absl::StatusOr<std::vector<protocol::Chat>> Earlier(const std::string& world,
                                                      uint32_t guild = 0);

  /// A later whisper starts the day again.
  absl::Status Wait(const std::string& world, const std::string& name,
                    const protocol::Chat& line);

  /// The oldest first, and once, as they're taken off the list.
  absl::StatusOr<std::vector<protocol::Chat>> TakeWaiting(
      const std::string& world, const std::string& name);

 private:
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_STORAGE_CHAT_LOG_H_
