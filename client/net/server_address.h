#ifndef NANOMMO_CLIENT_NET_SERVER_ADDRESS_H_
#define NANOMMO_CLIENT_NET_SERVER_ADDRESS_H_

#include <cstdint>
#include <string>
#include <string_view>

#include "absl/status/statusor.h"

namespace nanommo {

/// The login server's port, for an address that gives none.
inline constexpr uint16_t kLoginPort = 7778;

/// Where a login server is, as the player types it on the login screen.
struct ServerAddress {
  /// A name or an IPv4 address, in lower case.
  std::string host;
  uint16_t port = kLoginPort;

  /// As it's typed, with its port when it isn't the login server's own.
  std::string Text() const;

  bool operator==(const ServerAddress&) const = default;
};

/// The address in the text, host or host:port, as 192.168.1.20 or
/// play.example.com:7800, or why it isn't one, in the player's language.
absl::StatusOr<ServerAddress> ParseServerAddress(std::string_view text);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_SERVER_ADDRESS_H_
