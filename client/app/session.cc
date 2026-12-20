#include "client/app/session.h"

#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/substitute.h"

#include "client/i18n/translations.h"
#include "client/net/local_connection.h"
#include "common/terrain/lands.h"

namespace nanommo {

Session::Session(const Args& args, LoginScreen& login_screen, Loading& loading)
    : args_(args),
      login_screen_(login_screen),
      loading_(loading),
      started_offline_(!CanReachServers() || args.offline),
      offline_(started_offline_) {}

void Session::Enter(const Content& content) {
  const std::optional<std::string> token =
      std::exchange(entering_, std::nullopt);
  if (offline_) {
    connection_ = std::make_unique<LocalConnection>(content, Tr("Traveller"),
                                                    LandNamed(args_.land));
  } else if (const std::optional<protocol::WorldListing>& world =
                 login_screen_.world();
             world && token) {
    std::cout << "nanommo client: entering " << world->name() << " as "
              << login_screen_.character_name() << '\n';
    absl::StatusOr<std::unique_ptr<Link>> entered =
        servers_->Enter(*world, *token);
    if (entered.ok()) {
      connection_ = *std::move(entered);
    } else {
      login_screen_.ShowError(absl::Substitute(
          Tr("Couldn't reach the server: $0"), entered.status().message()));
    }
  }
}

bool Session::Poll() {
  if (!connection_) {
    return false;
  }
  bool moved = false;
  connection_->Poll();
  if (const std::optional<protocol::Move>& move = connection_->move();
      move && !next_ && !connecting_) {
    connecting_ = true;
    queue_.Start(
        [servers = servers_, move = *move] { return servers->Move(move); },
        [this, move = *move](absl::StatusOr<std::unique_ptr<Link>> next) {
          connecting_ = false;
          if (!connection_) {
            return;
          }
          if (const std::optional<protocol::Move>& asked = connection_->move();
              !asked || asked->token() != move.token()) {
            return;
          }
          if (next.ok()) {
            next_ = *std::move(next);
            std::cout << "nanommo client: moving to " << move.host() << ":"
                      << move.port() << '\n';
          } else {
            std::cerr << "nanommo client: " << next.status() << "\n";
            // The instance we're on has stopped ticking, so there's nothing
            // left to play here.
            Lost();
          }
        });
  }
  // Switch to the next instance once it has sent our world, which keeps the
  // loading screen up until then.
  if (next_) {
    next_->Poll();
    if (next_->world().you() != 0) {
      // What the instance we're leaving said as it sent us, such as why,
      // stays in the chat.
      next_->KeepChat(connection_->chat());
      connection_ = std::exchange(next_, nullptr);
      moved = true;
    } else if (!next_->connected()) {
      next_.reset();
      Lost();
    }
  }
  if (connection_ && !next_ && !connecting_ && !connection_->connected()) {
    Lost();
  }
  return moved;
}

void Session::Lost() {
  connection_.reset();
  login_screen_.ShowLost(Tr("Lost the connection to the server."));
}

void Session::LogIn(ServerSettings& settings) {
  login_screen_.set_server_note(ServerNote(login_screen_.server()));
  login_screen_.set_connecting(connecting_);
  std::optional<protocol::LoginRequest> request = login_screen_.Build();
  offline_ = login_screen_.TakeOffline();
  // The login that waited goes on once the player trusts the authority they
  // compared, which replaces one trusted before, with servers made again to
  // check with it.
  absl::Status answered;
  switch (login_screen_.TakeAnswer()) {
    case LoginScreen::Answer::kTrust:
      if (waiting_) {
        answered = TrustServerAuthority(waiting_->address, waiting_->learned);
        servers_.reset();
        request = std::move(waiting_->request);
      }
      waiting_.reset();
      break;
    case LoginScreen::Answer::kCancel:
      waiting_.reset();
      break;
    case LoginScreen::Answer::kNone:
      break;
  }
  if (!answered.ok()) {
    request.reset();
    login_screen_.ShowError(std::string(answered.message()));
  }
  if (!request || connecting_) {
    return;
  }
  struct Asked {
    std::shared_ptr<Servers> servers;
    absl::Status made;
    absl::StatusOr<protocol::LoginReply> reply;
    std::optional<absl::StatusOr<ServerAuthority>> met;
    std::optional<SavedAuthority> trusted;
  };
  const std::string address = login_screen_.server();
  connecting_ = true;
  queue_.Start(
      [servers = address == servers_at_ ? servers_ : nullptr, address,
       udp = args_.udp, request = *request] {
        Asked asked;
        asked.servers = servers;
        // The servers are made again for another address, and an address
        // that isn't one is the player's to put right.
        if (!asked.servers) {
          absl::StatusOr<std::unique_ptr<Servers>> created =
              Servers::Create(address, udp);
          if (absl::IsNotFound(created.status()) ||
              absl::IsDataLoss(created.status())) {
            // A server the client hasn't met, or one whose saved authority
            // holds no certificate, which the player is asked about again.
            asked.met = LearnServerAuthority(address);
            asked.trusted = TrustedFor(address);
            return asked;
          }
          if (!created.ok()) {
            asked.made = created.status();
            return asked;
          }
          asked.servers = *std::move(created);
        }
        asked.reply = asked.servers->Ask(request);
        if (absl::IsUnauthenticated(asked.reply.status())) {
          asked.trusted = TrustedFor(address);
        }
        // Another authority than the one the player trusted, which is theirs
        // to decide on, with the server's owner.
        if (asked.trusted) {
          asked.met = LearnServerAuthority(address);
        }
        return asked;
      },
      [this, settings = &settings, address, request = *request](Asked asked) {
        connecting_ = false;
        servers_ = std::move(asked.servers);
        servers_at_ = address;
        // The authority the server at the address sends now, for the player
        // to compare with what its owner hands out, beside the one they
        // trusted before, if there's one, while the login waits.
        if (asked.met) {
          if (!asked.met->ok()) {
            login_screen_.ShowError(
                absl::Substitute(Tr("Couldn't reach the server: $0"),
                                 asked.met->status().message()));
            return;
          }
          if (asked.trusted) {
            login_screen_.ShowChanged(address, asked.trusted->day,
                                      asked.trusted->fingerprint,
                                      (*asked.met)->fingerprint);
          } else {
            login_screen_.AskTrust(address, (*asked.met)->fingerprint);
          }
          waiting_ = PendingLogin{.request = request,
                                  .address = address,
                                  .learned = **std::move(asked.met)};
        } else if (!asked.made.ok()) {
          login_screen_.ShowError(
              absl::IsInvalidArgument(asked.made)
                  ? std::string(asked.made.message())
                  : absl::Substitute(Tr("Couldn't reach the server: $0"),
                                     asked.made.message()));
        } else if (!asked.reply.ok()) {
          login_screen_.ShowError(
              absl::Substitute(Tr("Couldn't reach the server: $0"),
                               asked.reply.status().message()));
        } else {
          // The Server row starts with the address of the last login that
          // succeeded, once the settings are saved.
          if (!request.username().empty() && asked.reply->ok()) {
            settings->last = servers_at_;
          }
          // A token for the character picked, into its world, behind the
          // loading screen. Anything else, the screen shows.
          const std::optional<protocol::WorldListing>& world =
              login_screen_.world();
          if (request.enter() && asked.reply->ok() && world) {
            entering_ = asked.reply->token();
            world_name_ = world->name();
            loading_.Cover();
          } else {
            login_screen_.Show(*asked.reply);
          }
        }
      });
}

void Session::StartOffline() {
  entering_ = "offline";
  world_name_ = Tr("Offline");
  loading_.Cover();
}

void Session::LogOut() {
  connection_.reset();
  next_.reset();
  offline_ = started_offline_;
}

}  // namespace nanommo
