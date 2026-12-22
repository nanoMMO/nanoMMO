#ifndef NANOMMO_CLIENT_NET_DATAGRAMS_H_
#define NANOMMO_CLIENT_NET_DATAGRAMS_H_

#include <cstddef>
#include <functional>
#include <span>
#include <string_view>

#include "asio/ip/udp.hpp"

namespace nanommo {

/// Hands over each datagram that waits at a socket that doesn't block, the
/// oldest first, and returns how many there were. A frame can be longer than a
/// server's tick, and a crowd's world comes as several datagrams, which one
/// read for each frame would leave to pile up.
std::size_t TakeDatagrams(asio::ip::udp::socket& socket, std::span<char> room,
                          const std::function<void(std::string_view)>& take);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_DATAGRAMS_H_
