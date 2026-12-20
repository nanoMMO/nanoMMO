#include "client/net/servers.h"

#include <cstdint>
#include <cstdlib>
#include <filesystem>  // NOLINT(build/c++17)
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "absl/status/status.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "asio/ssl/context.hpp"

#include "client/i18n/translations.h"
#include "client/net/authorities.h"
#include "client/net/connection.h"
#include "client/net/server_address.h"
#include "client/platform/args.h"
#include "client/ui/settings.h"
#include "common/protocol/login_client.h"
#include "common/protocol/tls.h"

namespace nanommo {
namespace {

// The file of the authority the player trusts for the address, beside the
// settings.
absl::StatusOr<std::string> TrustedFile(const ServerAddress& address) {
  return AuthorityFile(
      (std::filesystem::path(SettingsPath()).parent_path() / "authorities")
          .string(),
      address.host, address.port);
}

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
    // The login server names the world's host, which has to be one a player
    // could type, as the certificate's check skips an empty name.
    if (!ParseServerAddress(world.host()).ok()) {
      return absl::UnavailableError(
          absl::StrCat(world.name(), " is at an address that isn't one"));
    }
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
    if (!ParseServerAddress(move.host()).ok()) {
      return absl::UnavailableError(
          "the world handed this client to an address that isn't one");
    }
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

// An APK packed without the servers' authority learns one, as a download
// does.
bool CanReachServers() { return true; }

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

absl::StatusOr<ServerAuthority> LearnServerAuthority(
    const std::string& address) {
  absl::StatusOr<ServerAddress> parsed = ParseServerAddress(address);
  if (!parsed.ok()) {
    return parsed.status();
  }
  absl::StatusOr<LearnedAuthority> learned =
      LearnAuthority(parsed->host, parsed->port);
  if (!learned.ok()) {
    return learned.status();
  }
  return ServerAuthority{.fingerprint = std::move(learned->fingerprint),
                         .pem = std::move(learned->pem)};
}

absl::Status TrustServerAuthority(const std::string& address,
                                  const ServerAuthority& authority) {
  absl::StatusOr<ServerAddress> parsed = ParseServerAddress(address);
  if (!parsed.ok()) {
    return parsed.status();
  }
  absl::StatusOr<std::string> file = TrustedFile(*parsed);
  if (!file.ok()) {
    return file.status();
  }
  return SaveAuthority(
      *file, parsed->Text(), authority.pem,
      absl::FormatTime("%Y-%m-%d", absl::Now(), absl::LocalTimeZone()));
}

std::optional<SavedAuthority> TrustedFor(const std::string& address) {
  absl::StatusOr<ServerAddress> parsed = ParseServerAddress(address);
  if (!parsed.ok()) {
    return std::nullopt;
  }
  absl::StatusOr<std::string> file = TrustedFile(*parsed);
  return file.ok() ? ReadAuthority(*file) : std::nullopt;
}

// A variable set long ago and forgotten decides on the servers the player
// hasn't trusted, so the login screen names it.
std::string ServerNote(const std::string&) {
  const char* ours = std::getenv("NANOMMO_TLS_CA");
  return ours == nullptr
             ? ""
             : absl::Substitute(Tr("A server you haven't trusted is checked "
                                   "with $0, from NANOMMO_TLS_CA."),
                                ours);
}

absl::StatusOr<std::unique_ptr<Servers>> Servers::Create(
    const std::string& address, bool udp) {
  absl::StatusOr<ServerAddress> parsed = ParseServerAddress(address);
  if (!parsed.ok()) {
    return parsed.status();
  }
  // The player's for the address first, which ours can't stand in for, then
  // ours, and otherwise the player's asked.
  absl::StatusOr<std::string> saved = TrustedFile(*parsed);
  if (!saved.ok()) {
    return saved.status();
  }
  const std::optional<std::string> authority = AuthorityFor(*saved);
  if (!authority) {
    return absl::NotFoundError(
        absl::StrCat("this client hasn't met ", parsed->Text()));
  }
  if (*authority == *saved) {
    const std::optional<SavedAuthority> trusted = ReadAuthority(*saved);
    if (!trusted || trusted->fingerprint.empty()) {
      return absl::DataLossError(absl::StrCat(
          "the authority saved for ", parsed->Text(), " holds no certificate"));
    }
  }
  absl::StatusOr<asio::ssl::context> tls = ClientTls(*authority);
  if (!tls.ok()) {
    return tls.status();
  }
  return std::make_unique<NetworkServers>(*std::move(parsed), udp,
                                          *std::move(tls));
}

}  // namespace nanommo
