#ifndef NANOMMO_CLIENT_NET_AUTHORITIES_H_
#define NANOMMO_CLIENT_NET_AUTHORITIES_H_

#include <cstdint>
#include <optional>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

namespace nanommo {

/// The authorities a player trusted, a PEM file for each server's address.

/// The server- prefix keeps out Windows devices such as nul.
absl::StatusOr<std::string> AuthorityFile(const std::string& folder,
                                          const std::string& host,
                                          uint16_t port);

/// The day is as 2026-12-11.
absl::Status SaveAuthority(const std::string& file, const std::string& address,
                           const std::string& pem, const std::string& day);

struct SavedAuthority {
  /// Empty for a file the player copied there by hand.
  std::string day;
  /// The SHA-256 of its certificate, or empty for a file cut short.
  std::string fingerprint;
};

std::optional<SavedAuthority> ReadAuthority(const std::string& file);

/// A download's build, made with NANOMMO_PACKAGE.
#ifdef NANOMMO_PACKAGE
inline constexpr bool kPackaged = true;
#else
inline constexpr bool kPackaged = false;
#endif

/// The saved file, then NANOMMO_TLS_CA, then tls/ca.crt in developer builds.
std::optional<std::string> AuthorityFor(const std::string& saved,
                                        bool packaged = kPackaged);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_AUTHORITIES_H_
