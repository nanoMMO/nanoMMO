#ifndef NANOMMO_CLIENT_NET_SERVER_ADDRESS_H_
#define NANOMMO_CLIENT_NET_SERVER_ADDRESS_H_

#include <cstdint>
#include <string>
#include <string_view>

#include "absl/status/statusor.h"

namespace nanommo {

/// Default port of the login server.
inline constexpr uint16_t kLoginPort = 7778;

/// Login server address from the login screen.
struct ServerAddress {
  /// Lower case DNS name or IPv4 address.
  std::string host;
  uint16_t port = kLoginPort;

  /// Omits the port if it is kLoginPort.
  std::string Text() const;

  bool operator==(const ServerAddress&) const = default;
};

/// Parses host or host:port. The error message is translated.
absl::StatusOr<ServerAddress> ParseServerAddress(std::string_view text);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_SERVER_ADDRESS_H_
