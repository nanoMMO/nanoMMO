#ifndef NANOMMO_CLIENT_NET_DATAGRAMS_H_
#define NANOMMO_CLIENT_NET_DATAGRAMS_H_

#include <cstddef>
#include <functional>
#include <span>
#include <string_view>

#include "asio/ip/udp.hpp"

namespace nanommo {

/// Drains a non-blocking socket, oldest datagram first, and returns the count.
/// One read per frame would lag, since a snapshot can span several datagrams.
std::size_t TakeDatagrams(asio::ip::udp::socket& socket, std::span<char> room,
                          const std::function<void(std::string_view)>& take);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_DATAGRAMS_H_
