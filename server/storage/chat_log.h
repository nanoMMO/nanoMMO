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

/// The last lines of a world's chat and of each of its guilds, which a player
/// reads as they log in, and the whispers to characters who were offline, in
/// Redis lists, newest first, which all of the world's instances share.
class ChatLog {
 public:
  /// How many lines of the world and of a guild it keeps.
  static constexpr std::size_t kKept = 50;
  /// How long a whisper waits for a character who's offline, in seconds.
  static constexpr int64_t kWhispersWait = 24 * 60 * 60;

  explicit ChatLog(Redis& redis) : redis_(redis) {}

  /// Keeps a line said to the world, or with a guild, to that guild.
  absl::Status Keep(const std::string& world, const protocol::Chat& line,
                    uint32_t guild = 0);

  /// The lines kept for the world, or with a guild, for that guild, oldest
  /// first.
  absl::StatusOr<std::vector<protocol::Chat>> Earlier(const std::string& world,
                                                      uint32_t guild = 0);

  /// Keeps a whisper to the world's character of that name for a day, which
  /// a later whisper starts again.
  absl::Status Wait(const std::string& world, const std::string& name,
                    const protocol::Chat& line);

  /// The whispers waiting for the world's character of that name, oldest
  /// first, which it takes, so that they come once.
  absl::StatusOr<std::vector<protocol::Chat>> TakeWaiting(
      const std::string& world, const std::string& name);

 private:
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_STORAGE_CHAT_LOG_H_
