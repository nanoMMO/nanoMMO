#ifndef NANOMMO_GATEWAY_GATEWAY_H_
#define NANOMMO_GATEWAY_GATEWAY_H_

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "absl/status/statusor.h"
#include "asio/io_context.hpp"
#include "asio/ip/tcp.hpp"
#include "asio/ssl/context.hpp"

namespace nanommo {

/// name is what the server's certificate has to match.
struct Upstream {
  std::string host;
  uint16_t port = 0;
  std::string name;
  /// Whether it gets a LoginRequest with the page's address first.
  bool forwarded = false;
};

using Route = std::function<absl::StatusOr<Upstream>(std::string_view path)>;

using WorldAddress = std::function<absl::StatusOr<std::string>(
    std::string_view public_host, uint16_t port)>;

/// `/login`, or `/world/<host>/<port>` for the worlds in world_address.
Route Routes(Upstream login, WorldAddress world_address);

/// WebSocket to TLS proxy for the browser client, which can't open a TCP
/// connection. The server is the login server or a world.
///
/// ```
/// page                                 gateway                       server
///   |--GET /world/<host>/<port>, Upgrade->|                             |
///   |                                     | Routes(): path to Upstream  |
///   |                                     |--TCP connect, TLS handshake>|
///   |<--101 Switching Protocols-----------|                             |
///   |                                     |                             |
///   |--binary message-------------------->|                             |
///   |                                     |--payload------------------->|
///   |                                     |<--bytes---------------------|
///   |<--binary frame----------------------|                             |
/// ```
///
/// Errors before the 101 are sent as an HTTP status.
class Gateway {
 public:
  /// Same limit as the servers.
  static constexpr std::size_t kMaxMessage = 64 * 1024;

  /// Port 0 lets the system pick one.
  static absl::StatusOr<std::unique_ptr<Gateway>> Create(
      asio::io_context& io, uint16_t port, asio::ssl::context& tls,
      Route route);

  Gateway(const Gateway&) = delete;
  Gateway& operator=(const Gateway&) = delete;

  uint16_t port() const { return acceptor_.local_endpoint().port(); }

 private:
  Gateway(asio::io_context& io, asio::ssl::context& tls, Route route);

  void Accept();

  asio::ip::tcp::acceptor acceptor_;
  asio::ssl::context& tls_;
  Route route_;
};

}  // namespace nanommo

#endif  // NANOMMO_GATEWAY_GATEWAY_H_
