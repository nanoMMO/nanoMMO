#ifndef NANOMMO_COMMON_PROTOCOL_LOGIN_CLIENT_H_
#define NANOMMO_COMMON_PROTOCOL_LOGIN_CLIENT_H_

#include <chrono>
#include <cstdint>
#include <string>

#include "absl/status/statusor.h"
#include "asio/ssl/context.hpp"

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// How long a login waits for the login server once it has the address, through
/// connecting, handshake, ask and reply, past which a player has given up. The
/// address lookup can take longer, as asio waits on the system's.
inline constexpr std::chrono::seconds kLoginDeadline{5};

/// Sends the request to the login server over TLS and waits for the reply, or
/// says why not, DeadlineExceeded for a hung server or Unauthenticated for a
/// certificate from an authority tls doesn't trust.
absl::StatusOr<protocol::LoginReply> LogIn(
    const std::string& host, uint16_t port, asio::ssl::context& tls,
    const protocol::LoginRequest& request,
    std::chrono::milliseconds deadline = kLoginDeadline);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_LOGIN_CLIENT_H_
