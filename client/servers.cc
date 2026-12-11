#include "client/servers.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "absl/status/status.h"
#include "absl/strings/str_cat.h"
#include "asio/ssl/context.hpp"
#include "client/args.h"
#include "client/connection.h"
#include "client/files.h"
#include "client/server_address.h"
#include "protocol/login_client.h"
#include "protocol/settings.h"
#include "protocol/tls.h"

namespace nanommo {
namespace {

// Whether host is the machine it's said on.
bool ThisMachine(const std::string& host) {
  return host == "localhost" || host == "127.0.0.1" || host == "::1";
}

class NetworkServers final : public Servers {
 public:
  NetworkServers(ServerAddress address, bool udp, asio::ssl::context tls)
      : address_(std::move(address)), udp_(udp), tls_(std::move(tls)) {}

  absl::StatusOr<protocol::LoginReply> Ask(
      const protocol::LoginRequest& request) override {
    return LogIn(address_.host, address_.port, tls_, request);
  }

  absl::StatusOr<std::unique_ptr<Link>> Enter(
      const protocol::WorldListing& world, const std::string& token) override {
    absl::StatusOr<std::unique_ptr<Connection>> connection = Connection::Create(
        world.host(), static_cast<uint16_t>(world.port()), tls_, token, udp_);
    if (!connection.ok()) {
      std::string why(connection.status().message());
      // A world started without NANOMMO_PUBLIC_HOST gives localhost, which
      // from another machine is that machine, not the world's.
      if (ThisMachine(world.host()) && !ThisMachine(address_.host)) {
        absl::StrAppend(
            &why, ". ", world.name(), " says it's at ", world.host(),
            ": start its server with NANOMMO_PUBLIC_HOST=", address_.host);
      }
      return absl::UnavailableError(why);
    }
    return std::unique_ptr<Link>(*std::move(connection));
  }

  absl::StatusOr<std::unique_ptr<Link>> Move(
      const protocol::Move& move) override {
    absl::StatusOr<std::unique_ptr<Connection>> connection =
        Connection::Create(move.host(), static_cast<uint16_t>(move.port()),
                           tls_, move.token(), udp_);
    if (!connection.ok()) {
      return connection.status();
    }
    return std::unique_ptr<Link>(*std::move(connection));
  }

 private:
  ServerAddress address_;
  bool udp_;
  asio::ssl::context tls_;
};

}  // namespace

bool CanReachServers() {
#ifdef __ANDROID__
  // An APK is packed with the servers' certificate authority when the
  // repository had one, and an APK packed without it plays offline, as a page
  // without a gateway does.
  return Readable(FileSetting("NANOMMO_TLS_CA", "tls/ca.crt"));
#else
  return true;
#endif
}

std::optional<ServerRow> FirstServerRow(const std::optional<std::string>& host,
                                        const std::string& last) {
#ifdef __ANDROID__
  const std::string computer(kEmulatorsComputer);
  // Another app on the phone can start the game with a host, which fills the
  // row until a login succeeds, as on android-smoke.sh's emulator, and leaves
  // the player's last address alone after that.
  const bool started_with = host && last.empty();
#else
  const std::string computer(kThisComputer);
  const bool started_with = host.has_value();
#endif
  return ServerRow{
      .address = started_with ? *host : (last.empty() ? computer : last),
      .hint = computer};
}

absl::StatusOr<std::unique_ptr<Servers>> Servers::Create(
    const std::string& address, bool udp) {
  absl::StatusOr<ServerAddress> parsed = ParseServerAddress(address);
  if (!parsed.ok()) {
    return parsed.status();
  }
  absl::StatusOr<asio::ssl::context> tls =
      ClientTls(FileSetting("NANOMMO_TLS_CA", "tls/ca.crt"));
  if (!tls.ok()) {
    return tls.status();
  }
  return std::make_unique<NetworkServers>(*std::move(parsed), udp,
                                          *std::move(tls));
}

}  // namespace nanommo
