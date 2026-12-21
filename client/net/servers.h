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

/// The login screen's Server row as it starts.
struct ServerRow {
  std::string address;
  std::string hint;
};

/// The host given at the start, then the last that worked, then this computer.
std::optional<ServerRow> FirstServerRow(const std::optional<std::string>& host,
                                        const std::string& last);

/// For the player to compare with the fingerprint the server's owner hands out.
struct ServerAuthority {
  /// The SHA-256, as pairs of hexadecimal digits between colons.
  std::string fingerprint;
  std::string pem;
};

/// From a handshake that sends no login.
absl::StatusOr<ServerAuthority> LearnServerAuthority(
    const std::string& address);

/// Trusts it for the address from today, in place of an older one.
absl::Status TrustServerAuthority(const std::string& address,
                                  const ServerAuthority& authority);

/// The one the player trusted, if there is one.
std::optional<SavedAuthority> TrustedFor(const std::string& address);

/// A line for under the Server row, or empty.
std::string ServerNote(const std::string& address);

/// The login server and its worlds, reached through a gateway from a browser.
class Servers {
 public:
  /// NotFound is an authority we haven't met, and DataLoss one that's broken.
  static absl::StatusOr<std::unique_ptr<Servers>> Create(
      const std::string& address, bool udp);

  virtual ~Servers() = default;

  virtual absl::StatusOr<protocol::LoginReply> Ask(
      const protocol::LoginRequest& request) = 0;

  /// As the character the token's for.
  virtual absl::StatusOr<std::unique_ptr<Link>> Enter(
      const protocol::WorldListing& world, const std::string& token) = 0;

  /// To the instance the last one handed us over to.
  virtual absl::StatusOr<std::unique_ptr<Link>> Move(
      const protocol::Move& move) = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_SERVERS_H_
