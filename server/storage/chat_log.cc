#include "server/storage/chat_log.h"

#include <cstdint>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

#include "absl/strings/ascii.h"
#include "absl/strings/str_cat.h"

namespace nanommo {

namespace {

std::string ChatKey(const std::string& world, uint32_t guild) {
  return guild == 0 ? absl::StrCat("chat:", world)
                    : absl::StrCat("chat:", world, ":guild:", guild);
}

// By the name in lower case, as names are unique whatever their case.
std::string WaitingKey(const std::string& world, const std::string& name) {
  return absl::StrCat("whispers:", world, ":", absl::AsciiStrToLower(name));
}

// The lines as Redis lists them, newest first, turned oldest first, leaving
// out one that doesn't parse.
std::vector<protocol::Chat> Lines(const std::vector<std::string>& kept) {
  std::vector<protocol::Chat> lines;
  for (const std::string& bytes : std::views::reverse(kept)) {
    protocol::Chat line;
    if (line.ParseFromString(bytes)) {
      lines.push_back(std::move(line));
    }
  }
  return lines;
}

}  // namespace

absl::Status ChatLog::Keep(const std::string& world, const protocol::Chat& line,
                           uint32_t guild) {
  const std::string key = ChatKey(world, guild);
  return redis_.Transaction({{"LPUSH", key, line.SerializeAsString()},
                             {"LTRIM", key, "0", absl::StrCat(kKept - 1)}});
}

absl::StatusOr<std::vector<protocol::Chat>> ChatLog::Earlier(
    const std::string& world, uint32_t guild) {
  const absl::StatusOr<std::vector<std::vector<std::string>>> kept =
      redis_.Pipeline(
          {{"LRANGE", ChatKey(world, guild), "0", absl::StrCat(kKept - 1)}});
  if (!kept.ok()) {
    return kept.status();
  }
  return Lines(kept->front());
}

absl::Status ChatLog::Wait(const std::string& world, const std::string& name,
                           const protocol::Chat& line) {
  const std::string key = WaitingKey(world, name);
  return redis_.Transaction({{"LPUSH", key, line.SerializeAsString()},
                             {"LTRIM", key, "0", absl::StrCat(kKept - 1)},
                             {"EXPIRE", key, absl::StrCat(kWhispersWait)}});
}

absl::StatusOr<std::vector<protocol::Chat>> ChatLog::TakeWaiting(
    const std::string& world, const std::string& name) {
  const std::string key = WaitingKey(world, name);
  const absl::StatusOr<std::vector<std::vector<std::string>>> taken =
      redis_.Pipeline({{"LRANGE", key, "0", "-1"}, {"DEL", key}});
  if (!taken.ok()) {
    return taken.status();
  }
  return Lines(taken->front());
}

}  // namespace nanommo
