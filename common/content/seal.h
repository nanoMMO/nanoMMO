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

/// An AES-256 key, as a build seals its content pack with.
using ContentKey = std::array<uint8_t, 32>;

/// The key written as 64 lower-case hex digits, as `openssl rand -hex 32`
/// writes it, or std::nullopt for another length or another character. It
/// runs at compile time, which turns a bad build key into a build error.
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

/// The bytes sealed with AES-256-GCM, as a random 12-byte nonce, the
/// ciphertext and the 16-byte tag, which a changed byte fails.
absl::StatusOr<std::string> Seal(std::string_view plain, const ContentKey& key);

/// The bytes Seal sealed with the key, or why not, such as too few bytes, or
/// a tag that fails for another key or a changed byte.
absl::StatusOr<std::string> Unseal(std::string_view sealed,
                                   const ContentKey& key);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_SEAL_H_
