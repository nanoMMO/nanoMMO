#ifndef NANOMMO_CLIENT_SERVERS_H_
#define NANOMMO_CLIENT_SERVERS_H_

#include <memory>
#include <optional>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "client/authorities.h"
#include "client/link.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Whether this build can reach the servers at all. A page can through a
/// gateway, and a program on a computer or a phone can, as it learns the
/// servers' certificate authority when it has none of its own.
bool CanReachServers();

/// The login screen's Server row as it starts, with the address in it and the
/// hint it shows while it's empty.
struct ServerRow {
  std::string address;
  std::string hint;
};

/// The row, with the host the client was started with first, from the command
/// line, or from Android's intent before a login has succeeded, then the last
/// address a login succeeded at, then this computer, which is 10.0.2.2 from
/// Android's emulator. In a page, it's the gateway the page was opened with,
/// and a page opened without one has no row.
std::optional<ServerRow> FirstServerRow(const std::optional<std::string>& host,
                                        const std::string& last);

/// A login server's certificate authority, as a client learns it from a
/// server it hasn't met, for the player to compare with the fingerprint the
/// server's owner hands out.
struct ServerAuthority {
  /// The SHA-256 of its certificate, in pairs of hexadecimal digits between
  /// colons.
  std::string fingerprint;
  std::string pem;
};

/// The authority of the login server at the address, from a handshake that
/// sends no login, or why it can't be trusted.
absl::StatusOr<ServerAuthority> LearnServerAuthority(
    const std::string& address);

/// Keeps the authority as the one the client trusts for the address, from
/// today, for the logins that follow and the worlds the login server lists,
/// in place of one trusted before.
absl::Status TrustServerAuthority(const std::string& address,
                                  const ServerAuthority& authority);

/// The authority the player trusted for the address, which the client checks
/// the servers there with before ours, if there's one.
std::optional<SavedAuthority> TrustedFor(const std::string& address);

/// A line for the login screen, under the Server row, about how the client
/// reaches the servers at the address, which is empty when there's nothing
/// to say.
std::string ServerNote(const std::string& address);

/// The login server and the worlds it lists, over the network, and in a
/// browser, which gives us no sockets, through the gateway.
class Servers {
 public:
  /// The servers, with the login server at the address typed in the Server
  /// row, as host or host:port, or the gateway's, as ws://localhost:8090, in
  /// a page, and the worlds sent over UDP, or TCP. Or why not, as
  /// InvalidArgument in the player's language for an address that isn't one,
  /// NotFound for a server whose authority the client hasn't met, DataLoss for
  /// one whose saved authority holds no certificate, or another error, such as
  /// a certificate that won't load. The login server's answers are
  /// Unauthenticated for one from another authority.
  static absl::StatusOr<std::unique_ptr<Servers>> Create(
      const std::string& address, bool udp);

  virtual ~Servers() = default;

  /// The login server's answer to the request.
  virtual absl::StatusOr<protocol::LoginReply> Ask(
      const protocol::LoginRequest& request) = 0;

  /// Into the world, as the character the token's for.
  virtual absl::StatusOr<std::unique_ptr<Link>> Enter(
      const protocol::WorldListing& world, const std::string& token) = 0;

  /// To the world's instance its last one handed us over to.
  virtual absl::StatusOr<std::unique_ptr<Link>> Move(
      const protocol::Move& move) = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SERVERS_H_
