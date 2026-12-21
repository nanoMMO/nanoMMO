#ifndef NANOMMO_SERVER_NET_LISTEN_H_
#define NANOMMO_SERVER_NET_LISTEN_H_

#include <cstdint>
#include <span>
#include <vector>

#include "absl/status/status.h"
#include "asio/ip/tcp.hpp"
#include "asio/ip/udp.hpp"

namespace nanommo {

absl::Status Listen(asio::ip::tcp::acceptor& acceptor, uint16_t port);

absl::Status Bind(asio::ip::udp::socket& socket, uint16_t port);

/// The first port that's free for both. 0 lets the system pick for TCP.
absl::Status ListenAndBind(asio::ip::tcp::acceptor& acceptor,
                           asio::ip::udp::socket& socket,
                           std::span<const uint16_t> ports);

/// For 0, the system's pick and then random ones from 49152 to 65535, since
/// Windows can reserve a whole block of them for UDP.
std::vector<uint16_t> PortsToTry(uint16_t port);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_LISTEN_H_
