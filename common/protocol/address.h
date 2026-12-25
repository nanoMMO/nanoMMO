#ifndef NANOMMO_COMMON_PROTOCOL_ADDRESS_H_
#define NANOMMO_COMMON_PROTOCOL_ADDRESS_H_

#include <string_view>

#include "asio/ip/address.hpp"

namespace nanommo {

/// Loopback and RFC 1918.
bool IsPrivate(const asio::ip::address& address);

/// `client` as a proxy at `peer` names it. Taken from a private peer alone,
/// since others could make one up.
asio::ip::address Forwarded(const asio::ip::address& peer,
                            std::string_view client);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_ADDRESS_H_
