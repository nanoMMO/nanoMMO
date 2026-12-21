#ifndef NANOMMO_COMMON_PROTOCOL_TLS_H_
#define NANOMMO_COMMON_PROTOCOL_TLS_H_

#include <chrono>
#include <cstdint>
#include <string>
#include <system_error>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "asio/ip/tcp.hpp"
#include "asio/ssl/context.hpp"
#include "asio/ssl/stream.hpp"

namespace nanommo {

using TlsStream = asio::ssl::stream<asio::ip::tcp::socket>;

/// TLS 1.3 for a server, from PEM files.
absl::StatusOr<asio::ssl::context> ServerTls(const std::string& certificate,
                                             const std::string& key);

/// TLS 1.3 for a client that trusts this authority alone.
absl::StatusOr<asio::ssl::context> ClientTls(const std::string& authority);

/// Has the handshake check the host's name. Call it before the handshake.
absl::Status ExpectName(TlsStream& stream, const std::string& host);

/// Why the handshake failed, and what to do about it.
std::string HandshakeError(TlsStream& stream, const std::string& host,
                           const std::error_code& error);

/// Whether it failed on a certificate from an authority we don't trust.
bool AnotherAuthority(TlsStream& stream);

struct LearnedAuthority {
  /// As PEM, for ClientTls.
  std::string pem;
  /// As openssl x509 -fingerprint -sha256 prints it.
  std::string fingerprint;
};

/// The fingerprint of the first certificate in pem.
absl::StatusOr<std::string> Fingerprint(const std::string& pem);

/// The authority a server's chain ends in, for the player to compare.
absl::StatusOr<LearnedAuthority> LearnAuthority(
    const std::string& host, uint16_t port,
    std::chrono::milliseconds deadline = std::chrono::seconds(5));

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_TLS_H_
