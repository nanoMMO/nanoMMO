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

/// TLS 1.3 server context from PEM files.
absl::StatusOr<asio::ssl::context> ServerTls(const std::string& certificate,
                                             const std::string& key);

/// TLS 1.3 client context that trusts this authority alone.
absl::StatusOr<asio::ssl::context> ClientTls(const std::string& authority);

/// Enables hostname verification. Call before the handshake.
absl::Status ExpectName(TlsStream& stream, const std::string& host);

/// Readable cause of a failed handshake, with a hint for the fix.
std::string HandshakeError(TlsStream& stream, const std::string& host,
                           const std::error_code& error);

/// Whether the certificate comes from an untrusted authority.
bool AnotherAuthority(TlsStream& stream);

struct LearnedAuthority {
  /// PEM, accepted by ClientTls().
  std::string pem;
  /// SHA-256 in the format of openssl x509 -fingerprint -sha256.
  std::string fingerprint;
};

/// Fingerprint of the first certificate in the PEM.
absl::StatusOr<std::string> Fingerprint(const std::string& pem);

/// Reads the root of the server's chain, for trust on first use.
absl::StatusOr<LearnedAuthority> LearnAuthority(
    const std::string& host, uint16_t port,
    std::chrono::milliseconds deadline = std::chrono::seconds(5));

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_TLS_H_
