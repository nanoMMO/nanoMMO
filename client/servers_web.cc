#include <emscripten.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "absl/status/status.h"
#include "absl/strings/str_cat.h"
#include "client/servers.h"
#include "client/translations.h"
#include "client/websocket_link.h"

namespace nanommo {
namespace {

// The gateway the page was opened with, as in
// nanommo_client.html?gateway=ws://localhost:8090, or nothing.
std::string PageGateway() {
  return emscripten_run_script_string(
      "new URLSearchParams(window.location.search).get('gateway') || ''");
}

// A page can't open a socket, but it can open a WebSocket, to the gateway,
// which carries each one to the login server or a world, over TLS. The worlds
// come over that one stream, as a page has no UDP either.
class GatewayServers final : public Servers {
 public:
  explicit GatewayServers(std::string gateway) : gateway_(std::move(gateway)) {}

  absl::StatusOr<protocol::LoginReply> Ask(
      const protocol::LoginRequest& request) override {
    return AskOverWebSocket(absl::StrCat(gateway_, "/login"), request);
  }

  absl::StatusOr<std::unique_ptr<Link>> Enter(
      const protocol::WorldListing& world, const std::string& token) override {
    return Open(world.host(), world.port(), token);
  }

  absl::StatusOr<std::unique_ptr<Link>> Move(
      const protocol::Move& move) override {
    return Open(move.host(), move.port(), move.token());
  }

 private:
  // The world at host and port, as the login server lists it, through the
  // gateway.
  absl::StatusOr<std::unique_ptr<Link>> Open(const std::string& host,
                                             uint32_t port,
                                             const std::string& token) {
    absl::StatusOr<std::unique_ptr<WebSocketLink>> link = WebSocketLink::Open(
        absl::StrCat(gateway_, "/world/", host, "/", port), token);
    if (!link.ok()) {
      return link.status();
    }
    return std::unique_ptr<Link>(*std::move(link));
  }

  std::string gateway_;
};

}  // namespace

bool CanReachServers() { return !PageGateway().empty(); }

// A page opened with a gateway has it in the Server row, and a page opened
// without one plays offline from the start.
std::optional<ServerRow> FirstServerRow(const std::optional<std::string>&,
                                        const std::string&) {
  std::string gateway = PageGateway();
  if (gateway.empty()) {
    return std::nullopt;
  }
  return ServerRow{.address = std::move(gateway),
                   .hint = "ws://localhost:8090"};
}

// The browser checks the gateway's certificate with the authorities it
// trusts, and the gateway checks the servers' with ours.
absl::StatusOr<ServerAuthority> LearnServerAuthority(const std::string&) {
  return absl::UnimplementedError("a page trusts the browser's authorities");
}

absl::Status TrustServerAuthority(const std::string&, const ServerAuthority&) {
  return absl::UnimplementedError("a page trusts the browser's authorities");
}

std::optional<SavedAuthority> TrustedFor(const std::string&) {
  return std::nullopt;
}

// A gateway at ws:// gets the password as the page sends it, which those on
// the network between can read, where wss:// keeps it private. One on this
// machine keeps it off the network, at localhost or 127.0.0.1, without a name
// and an @ before them, which would send the page elsewhere.
std::string ServerNote(const std::string& address) {
  constexpr std::string_view kPlain = "ws://";
  if (!address.starts_with(kPlain)) {
    return "";
  }
  const std::string_view rest = std::string_view(address).substr(kPlain.size());
  const std::string_view authority = rest.substr(0, rest.find_first_of("/?#"));
  const std::string_view host = authority.substr(0, authority.find(':'));
  const bool here = (host == "localhost" || host == "127.0.0.1") &&
                    authority.find('@') == std::string_view::npos;
  return here ? "" : Tr("ws:// carries the password as plain text.");
}

// The Server row has the gateway's address, which the page opens its
// WebSockets to.
absl::StatusOr<std::unique_ptr<Servers>> Servers::Create(
    const std::string& address, bool) {
  if (!address.starts_with("ws://") && !address.starts_with("wss://")) {
    return absl::InvalidArgumentError(
        Tr("A gateway's address starts with ws:// or wss://, as "
           "ws://localhost:8090 does."));
  }
  return std::make_unique<GatewayServers>(address);
}

}  // namespace nanommo
