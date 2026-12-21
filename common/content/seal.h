#ifndef NANOMMO_COMMON_CONTENT_SEAL_H_
#define NANOMMO_COMMON_CONTENT_SEAL_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "absl/status/statusor.h"

namespace nanommo {

/// An AES-256 key.
using ContentKey = std::array<uint8_t, 32>;

/// From 64 lower-case hex digits, at compile time to catch a bad build key.
constexpr std::optional<ContentKey> KeyFromHex(std::string_view hex) {
  constexpr std::string_view kDigits = "0123456789abcdef";
  ContentKey key{};
  if (hex.size() != 2 * key.size()) {
    return std::nullopt;
  }
  for (size_t i = 0; i < hex.size(); ++i) {
    const size_t digit = kDigits.find(hex[i]);
    if (digit == std::string_view::npos) {
      return std::nullopt;
    }
    key[i / 2] = static_cast<uint8_t>((key[i / 2] << 4) | digit);
  }
  return key;
}

/// AES-256-GCM, as a random 12-byte nonce, the ciphertext and the 16-byte tag.
absl::StatusOr<std::string> Seal(std::string_view plain, const ContentKey& key);

/// Fails for another key or a changed byte.
absl::StatusOr<std::string> Unseal(std::string_view sealed,
                                   const ContentKey& key);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_SEAL_H_
