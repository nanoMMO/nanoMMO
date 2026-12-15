#ifndef NANOMMO_CLIENT_NET_AUTHORITIES_H_
#define NANOMMO_CLIENT_NET_AUTHORITIES_H_

#include <cstdint>
#include <optional>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

namespace nanommo {

// The authorities a player trusted, one for a server's address, kept as PEM
// files in a folder, which ClientTls loads, with a line before saying which
// address it's for and the day it was trusted.

/// The authority file in folder, as server-192.168.1.20_7778.pem, or why host
/// can't name one. Hosts of letters, digits, dots and dashes, not led by a dot,
/// keep paths out, and server- keeps out Windows devices such as nul.
absl::StatusOr<std::string> AuthorityFile(const std::string& folder,
                                          const std::string& host,
                                          uint16_t port);

/// Keeps pem in file as the authority trusted for the address from day, as
/// 2026-12-11, in place of one it had, and makes the folder if it has to. The
/// player alone can read and write both.
absl::Status SaveAuthority(const std::string& file, const std::string& address,
                           const std::string& pem, const std::string& day);

/// An authority the player trusted, as its file keeps it.
struct SavedAuthority {
  /// The day it was trusted, as 2026-12-11, and empty for a file the player
  /// copied there by hand.
  std::string day;
  /// The SHA-256 of its certificate, as LearnAuthority gives it, and empty for
  /// a file that holds none, such as one cut short.
  std::string fingerprint;
};

/// The authority in file, if there's a file.
std::optional<SavedAuthority> ReadAuthority(const std::string& file);

/// Whether this is a download's build, made with NANOMMO_PACKAGE.
#ifdef NANOMMO_PACKAGE
inline constexpr bool kPackaged = true;
#else
inline constexpr bool kPackaged = false;
#endif

/// The file to check an address's servers by, saved if it exists, then
/// NANOMMO_TLS_CA, then in developer builds tls/ca.crt in the repository or
/// working folder, which downloads skip as anyone could fill it.
std::optional<std::string> AuthorityFor(const std::string& saved,
                                        bool packaged = kPackaged);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_AUTHORITIES_H_
