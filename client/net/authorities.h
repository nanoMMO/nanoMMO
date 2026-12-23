#ifndef NANOMMO_CLIENT_NET_AUTHORITIES_H_
#define NANOMMO_CLIENT_NET_AUTHORITIES_H_

#include <cstdint>
#include <optional>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

namespace nanommo {

/// Certificate authorities the player has trusted, one PEM file per server.

/// The server- prefix avoids reserved Windows device names such as nul.
absl::StatusOr<std::string> AuthorityFile(const std::string& folder,
                                          const std::string& host,
                                          uint16_t port);

/// Writes the file atomically. day is YYYY-MM-DD.
absl::Status SaveAuthority(const std::string& file, const std::string& address,
                           const std::string& pem, const std::string& day);

struct SavedAuthority {
  /// YYYY-MM-DD. Empty if the file has no header line.
  std::string day;
  /// SHA-256 of the certificate. Empty if the PEM doesn't parse.
  std::string fingerprint;
};

std::optional<SavedAuthority> ReadAuthority(const std::string& file);

/// True in release builds, configured with NANOMMO_PACKAGE.
#ifdef NANOMMO_PACKAGE
inline constexpr bool kPackaged = true;
#else
inline constexpr bool kPackaged = false;
#endif

/// Tries the saved file, NANOMMO_TLS_CA, then tls/ca.crt unless packaged.
std::optional<std::string> AuthorityFor(const std::string& saved,
                                        bool packaged = kPackaged);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_AUTHORITIES_H_
