#ifndef NANOMMO_COMMON_PROTOCOL_CHAT_H_
#define NANOMMO_COMMON_PROTOCOL_CHAT_H_

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace nanommo {

/// In bytes, which is at least fifty characters in UTF-8.
constexpr std::size_t kMaxChatLength = 200;

/// The line trimmed, with control characters as spaces, if it's a valid one.
std::optional<std::string> CleanChat(std::string_view text);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_CHAT_H_
