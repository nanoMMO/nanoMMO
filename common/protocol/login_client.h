#ifndef NANOMMO_COMMON_PROTOCOL_LOGIN_CLIENT_H_
#define NANOMMO_COMMON_PROTOCOL_LOGIN_CLIENT_H_

#include <chrono>
#include <cstdint>
#include <string>

#include "absl/status/statusor.h"
#include "asio/ssl/context.hpp"

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// DNS resolution can exceed it, since asio calls the blocking system resolver.
inline constexpr std::chrono::seconds kLoginDeadline{5};

/// Sends one request over TLS and blocks for the reply. Unauthenticated if
/// `tls` doesn't trust the certificate's authority.
absl::StatusOr<protocol::LoginReply> LogIn(
    const std::string& host, uint16_t port, asio::ssl::context& tls,
    const protocol::LoginRequest& request,
    std::chrono::milliseconds deadline = kLoginDeadline);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_LOGIN_CLIENT_H_
