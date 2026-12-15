#ifndef NANOMMO_SERVER_NET_LISTEN_H_
#define NANOMMO_SERVER_NET_LISTEN_H_

#include <cstdint>
#include <span>
#include <vector>

#include "absl/status/status.h"
#include "asio/ip/tcp.hpp"
#include "asio/ip/udp.hpp"

namespace nanommo {

/// Opens the acceptor on the port, on all addresses, and starts listening.
absl::Status Listen(asio::ip::tcp::acceptor& acceptor, uint16_t port);

/// Opens the socket on the port, on all addresses, for datagrams.
absl::Status Bind(asio::ip::udp::socket& socket, uint16_t port);

/// Listens on TCP and binds UDP on the first of `ports` free for both, where 0
/// lets the system pick for TCP. It closes what it opened for a port that
/// failed, and returns why the last one failed when none worked.
absl::Status ListenAndBind(asio::ip::tcp::acceptor& acceptor,
                           asio::ip::udp::socket& socket,
                           std::span<const uint16_t> ports);

/// The ports a server on `port` tries, that port alone, or for 0 the system's
/// pick and then random ones from 49152 to 65535, since asking again can give
/// the next number, and Windows can reserve a whole block of them for UDP.
std::vector<uint16_t> PortsToTry(uint16_t port);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_LISTEN_H_
