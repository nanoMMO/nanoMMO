#ifndef NANOMMO_CLIENT_APP_SESSION_H_
#define NANOMMO_CLIENT_APP_SESSION_H_

#include <memory>
#include <optional>
#include <string>

#include "client/net/link.h"
#include "client/net/servers.h"
#include "client/platform/args.h"
#include "client/platform/main_loop_queue.h"
#include "client/render/loading.h"
#include "client/ui/login_screen.h"
#include "client/ui/settings.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A login that waits on the player's answer about the authority of the server
/// at the address, with the authority the client learned there, which Trust
/// saves.
struct PendingLogin {
  protocol::LoginRequest request;
  std::string address;
  ServerAuthority learned;
};

/// The way from the login screen into a world and back out. The login
/// screen's requests go to the servers on threads of their own, and their
/// answers come back through the main loop's queue. A token from the login
/// enters the world behind the loading screen, a Move from the world takes us
/// to its next instance, and a lost connection or a logout goes back to the
/// login screen. Offline, the world is the client's own, which --offline asks
/// for, as does a page opened without a gateway to the servers. Play offline on
/// the login screen asks for it too, until the player logs out.
class Session {
 public:
  Session(const Args& args, LoginScreen& login_screen, Loading& loading);

  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;

  /// The answers the servers sent since the last frame, which go on with the
  /// login or the move that asked for them.
  void RunQueued() { queue_.Run(); }

  /// The world we're in, or nullptr while we're logging in.
  Link* connection() const { return connection_.get(); }

  /// Whether we have a token for a world and wait for the loading screen to
  /// cover the screen to enter it.
  bool entering() const { return entering_.has_value(); }

  /// Whether we're on our way to another instance of the world, or waiting on
  /// the servers, which keeps the loading screen up.
  bool moving() const { return next_ != nullptr || connecting_; }

  bool offline() const { return offline_; }

  /// The name of the world we're entering, or are in, for the loading screen.
  const std::string& world_name() const { return world_name_; }

  /// Enters the world with the token, or the client's own world offline, once
  /// the loading screen covers the frame that entering holds up.
  void Enter(const Content& content);

  /// Polls the world, moves to the instance the world sends us to once that
  /// has sent our world, and goes back to the login screen if the connection
  /// is lost. True in the frame we move, whose keys start afresh.
  bool Poll();

  /// The login screen, with what the player asks the servers for there and
  /// the answers about the servers' authorities, in the frame's GUI. The
  /// address of a login that succeeded goes into the servers' settings.
  void LogIn(ServerSettings& settings);

  /// Offline, there's nothing to log in to, so we go straight in, and logging
  /// out starts a world afresh.
  void StartOffline();

  void LogOut();

 private:
  void Lost();

  const Args& args_;
  LoginScreen& login_screen_;
  Loading& loading_;
  MainLoopQueue queue_;
  const bool started_offline_;
  bool offline_;
  // The servers at the address in the login screen's Server row, made as a
  // login first asks for them there.
  std::shared_ptr<Servers> servers_;
  std::string servers_at_;
  bool connecting_ = false;
  std::optional<PendingLogin> waiting_;
  std::unique_ptr<Link> connection_;
  // The world's next instance, while we move to it.
  std::unique_ptr<Link> next_;
  // The token we enter the world with, once the loading screen's up.
  std::optional<std::string> entering_;
  std::string world_name_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_APP_SESSION_H_
