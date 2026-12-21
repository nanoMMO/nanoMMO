#ifndef NANOMMO_CLIENT_NET_SERVER_ADDRESS_H_
#define NANOMMO_CLIENT_NET_SERVER_ADDRESS_H_

#include <cstdint>
#include <string>
#include <string_view>

#include "absl/status/statusor.h"

namespace nanommo {

/// The login server's port, for an address without one.
inline constexpr uint16_t kLoginPort = 7778;

/// Where a login server is, as the player types it on the login screen.
struct ServerAddress {
  /// A name or an IPv4 address, in lower case.
  std::string host;
  uint16_t port = kLoginPort;

  /// With its port when it isn't kLoginPort.
  std::string Text() const;

  bool operator==(const ServerAddress&) const = default;
};

/// host or host:port. The error is in the player's language.
absl::StatusOr<ServerAddress> ParseServerAddress(std::string_view text);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_SERVER_ADDRESS_H_
