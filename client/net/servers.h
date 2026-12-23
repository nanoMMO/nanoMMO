#ifndef NANOMMO_CLIENT_NET_SERVERS_H_
#define NANOMMO_CLIENT_NET_SERVERS_H_

#include <memory>
#include <optional>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "client/net/authorities.h"
#include "client/net/link.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

bool CanReachServers();

/// Initial value and hint of the server field on the login screen.
struct ServerRow {
  std::string address;
  std::string hint;
};

/// The host argument, the last address that worked, or localhost. nullopt in a
/// browser without a gateway.
std::optional<ServerRow> FirstServerRow(const std::optional<std::string>& host,
                                        const std::string& last);

/// Certificate authority of a server, for trust on first use.
struct ServerAuthority {
  /// SHA-256 as colon-separated hex pairs.
  std::string fingerprint;
  std::string pem;
};

/// Read from a TLS handshake, before credentials are sent.
absl::StatusOr<ServerAuthority> LearnServerAuthority(
    const std::string& address);

/// Saves it for the address, in place of an older one.
absl::Status TrustServerAuthority(const std::string& address,
                                  const ServerAuthority& authority);

/// The saved one, or nullopt.
std::optional<SavedAuthority> TrustedFor(const std::string& address);

/// Notice under the server field. Empty if none.
std::string ServerNote(const std::string& address);

/// Login server client, which opens links to world servers.
class Servers {
 public:
  /// NotFound without a known authority, DataLoss if the saved one is broken.
  static absl::StatusOr<std::unique_ptr<Servers>> Create(
      const std::string& address, bool udp);

  virtual ~Servers() = default;

  virtual absl::StatusOr<protocol::LoginReply> Ask(
      const protocol::LoginRequest& request) = 0;

  /// token comes from LoginReply and selects the character.
  virtual absl::StatusOr<std::unique_ptr<Link>> Enter(
      const protocol::WorldListing& world, const std::string& token) = 0;

  /// Follows a handover to another instance of the world.
  virtual absl::StatusOr<std::unique_ptr<Link>> Move(
      const protocol::Move& move) = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_SERVERS_H_
