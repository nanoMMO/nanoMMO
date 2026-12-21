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

/// The name is the one its certificate has to have.
struct Upstream {
  std::string host;
  uint16_t port = 0;
  std::string name;
};

using Route = std::function<absl::StatusOr<Upstream>(std::string_view path)>;

using WorldAddress = std::function<absl::StatusOr<std::string>(
    std::string_view public_host, uint16_t port)>;

/// `/login`, and `/world/<host>/<port>` for the worlds the lookup finds.
Route Routes(Upstream login, WorldAddress world_address);

/// Relays a page's messages to a server over TLS, and its bytes back.
class Gateway {
 public:
  /// The servers have the same limit.
  static constexpr std::size_t kMaxMessage = 64 * 1024;

  /// Port 0 picks a free one.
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
