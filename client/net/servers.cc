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
#include "client/platform/files.h"
#include "client/ui/settings.h"
#include "common/protocol/login_client.h"
#include "common/protocol/tls.h"

namespace nanommo {
namespace {

absl::StatusOr<std::string> TrustedFile(const ServerAddress& address) {
  return AuthorityFile(
      (std::filesystem::path(SettingsPath()).parent_path() / "authorities")
          .string(),
      address.host, address.port);
}

// Comes with the client, for servers such as ours.
absl::StatusOr<std::string> ShippedFile(const ServerAddress& address) {
  return AuthorityFile(absl::StrCat(AppFolder(), "authorities"), address.host,
                       address.port);
}

bool ThisMachine(const std::string& host) {
  return host == "localhost" || host == "127.0.0.1" || host == "::1";
}

class NetworkServers final : public Servers {
 public:
  NetworkServers(ServerAddress address, bool udp, asio::ssl::context tls)
      : address_(std::move(address)), udp_(udp), tls_(std::move(tls)) {}

  std::optional<absl::StatusOr<protocol::LoginReply>> Ask(
      const protocol::LoginRequest& request) override {
    return LogIn(address_.host, address_.port, tls_, request);
  }

  absl::StatusOr<std::unique_ptr<Link>> Enter(
      const protocol::WorldListing& world, const std::string& token) override {
    // OpenSSL skips the hostname check for an empty name.
    if (!ParseServerAddress(world.host()).ok()) {
      return absl::UnavailableError(
          absl::StrCat(world.name(), " is at an address that isn't one"));
    }
    absl::StatusOr<std::unique_ptr<Connection>> connection = Connection::Create(
        world.host(), static_cast<uint16_t>(world.port()), tls_, token, udp_);
    if (!connection.ok()) {
      std::string why(connection.status().message());
      // World servers announce localhost unless NANOMMO_PUBLIC_HOST is set.
      if (ThisMachine(world.host()) && !ThisMachine(address_.host)) {
        absl::StrAppend(
            &why, ". ", world.name(), " says it's at ", world.host(),
            ": start that server with NANOMMO_PUBLIC_HOST=", address_.host);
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

// client/CMakeLists.txt defines NANOMMO_SERVER.
ServerRow FirstServerRow(const std::optional<std::string>& host,
                         const std::string& last) {
#ifdef __ANDROID__
  // Another app can pass a host. The saved address has priority.
  const bool started_with = host && last.empty();
#else
  const bool started_with = host.has_value();
#endif
  return ServerRow{
      .address = started_with ? *host : (last.empty() ? NANOMMO_SERVER : last),
      .hint = NANOMMO_SERVER};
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
  const absl::StatusOr<std::string> saved = TrustedFile(*parsed);
  const absl::StatusOr<std::string> shipped = ShippedFile(*parsed);
  if (!saved.ok() || !shipped.ok()) {
    return std::nullopt;
  }
  const std::optional<std::string> used = AuthorityFor(*saved, *shipped);
  return used == *saved || used == *shipped ? ReadAuthority(*used)
                                            : std::nullopt;
}

// NANOMMO_TLS_CA applies to servers without a saved authority.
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
  // An authority saved by the player takes precedence.
  absl::StatusOr<std::string> saved = TrustedFile(*parsed);
  if (!saved.ok()) {
    return saved.status();
  }
  const absl::StatusOr<std::string> shipped = ShippedFile(*parsed);
  if (!shipped.ok()) {
    return shipped.status();
  }
  const std::optional<std::string> authority = AuthorityFor(*saved, *shipped);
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
