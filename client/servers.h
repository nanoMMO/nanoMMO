#ifndef NANOMMO_CLIENT_SERVERS_H_
#define NANOMMO_CLIENT_SERVERS_H_

#include <memory>
#include <optional>
#include <string>

#include "absl/status/statusor.h"
#include "client/link.h"
#include "protocol/nanommo.pb.h"

namespace nanommo {

/// Whether this build can reach the servers at all. A page can through a
/// gateway, and an Android app can when its APK has the servers' certificate
/// authority.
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
/// Android's emulator. A page has no row.
std::optional<ServerRow> FirstServerRow(const std::optional<std::string>& host,
                                        const std::string& last);

/// The login server and the worlds it lists, over the network. In a browser,
/// which gives us no sockets, each says why it can't be reached.
class Servers {
 public:
  /// The servers, with the login server at the address typed in the Server
  /// row, as host or host:port, and the worlds sent over UDP, or TCP. Or why
  /// not, as InvalidArgument in the player's language for an address that
  /// isn't one, or another error, such as a certificate that won't load.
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
