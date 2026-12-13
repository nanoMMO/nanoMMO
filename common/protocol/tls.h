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

/// TLS 1.3 for a server, with its certificate and its private key, from PEM
/// files.
absl::StatusOr<asio::ssl::context> ServerTls(const std::string& certificate,
                                             const std::string& key);

/// TLS 1.3 for a client, which trusts the certificates our authority signed,
/// and no others.
absl::StatusOr<asio::ssl::context> ClientTls(const std::string& authority);

/// Has a client's handshake check that the server's certificate names host,
/// a domain name or an address, in a way HandshakeError can tell apart. Or
/// why it can't, for a host that's empty, which would turn the check off, or
/// has a NUL in it, which OpenSSL won't check for.
absl::Status ExpectName(TlsStream& stream, const std::string& host);

/// Why a client's handshake with host failed, and what to do about it.
std::string HandshakeError(TlsStream& stream, const std::string& host,
                           const std::error_code& error);

/// Whether a client's handshake failed on a certificate from an authority
/// other than the one it trusts.
bool AnotherAuthority(TlsStream& stream);

/// A server's certificate authority, as a client learns it from the server.
struct LearnedAuthority {
  /// Its certificate, as PEM, which ClientTls loads.
  std::string pem;
  /// The SHA-256 of its certificate, in pairs of hexadecimal digits between
  /// colons, as openssl x509 -fingerprint -sha256 prints it.
  std::string fingerprint;
};

/// The SHA-256 of the first certificate in pem, as LearnedAuthority has it,
/// or why pem doesn't hold one.
absl::StatusOr<std::string> Fingerprint(const std::string& pem);

/// The authority at the end of the chain the server at host and port sends, for
/// a client that hasn't met the server, or why not. Its handshake checks that
/// the server holds the key of the certificate it sends, and the signatures,
/// dates and name are checked after, on a connection that closes before a login
/// goes on it. The chain has to be the servers' certificate, which names host,
/// then an authority's that signed its own and the servers', and no other, as
/// scripts/certificates.sh makes them and a trusting client checks them.
absl::StatusOr<LearnedAuthority> LearnAuthority(
    const std::string& host, uint16_t port,
    std::chrono::milliseconds deadline = std::chrono::seconds(5));

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_TLS_H_
