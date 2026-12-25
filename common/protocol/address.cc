#include "common/protocol/address.h"

#include <string>
#include <string_view>
#include <system_error>

#include "asio/ip/address.hpp"
#include "asio/ip/address_v4.hpp"

namespace nanommo {

bool IsPrivate(const asio::ip::address& address) {
  if (address.is_loopback()) {
    return true;
  }
  if (!address.is_v4()) {
    return false;
  }
  const asio::ip::address_v4::bytes_type bytes = address.to_v4().to_bytes();
  return bytes[0] == 10 || (bytes[0] == 172 && (bytes[1] & 0xf0) == 16) ||
         (bytes[0] == 192 && bytes[1] == 168);
}

asio::ip::address Forwarded(const asio::ip::address& peer,
                            std::string_view client) {
  if (!IsPrivate(peer)) {
    return peer;
  }
  std::error_code error;
  const asio::ip::address address =
      asio::ip::make_address(std::string(client), error);
  return error ? peer : address;
}

}  // namespace nanommo
