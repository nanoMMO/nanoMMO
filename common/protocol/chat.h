#ifndef NANOMMO_COMMON_PROTOCOL_CHAT_H_
#define NANOMMO_COMMON_PROTOCOL_CHAT_H_

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace nanommo {

/// Bytes of UTF-8.
constexpr std::size_t kMaxChatLength = 200;

/// Trims and blanks control characters. nullopt if empty or too long.
std::optional<std::string> CleanChat(std::string_view text);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_CHAT_H_
