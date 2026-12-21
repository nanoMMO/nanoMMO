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

/// A login that waits for the player to trust the server's authority.
struct PendingLogin {
  protocol::LoginRequest request;
  std::string address;
  ServerAuthority learned;
};

/// The way from the login screen into a world and back out.
class Session {
 public:
  Session(const Args& args, LoginScreen& login_screen, Loading& loading);

  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;

  /// Goes on with what the servers answered since the last frame.
  void RunQueued() { queue_.Run(); }

  /// nullptr while we're logging in.
  Link* connection() const { return connection_.get(); }

  /// We have a token, and wait for the loading screen to cover the screen.
  bool entering() const { return entering_.has_value(); }

  /// On our way to another instance, or waiting on the servers.
  bool moving() const { return next_ != nullptr || connecting_; }

  bool offline() const { return offline_; }

  const std::string& world_name() const { return world_name_; }

  /// Holds up the frame, which is why the loading screen covers it first.
  void Enter(const Content& content);

  /// True in the frame we move to another instance, whose keys start afresh.
  bool Poll();

  /// The address of a login that succeeded goes into settings.
  void LogIn(ServerSettings& settings);

  /// Goes straight in, and logging out starts a world afresh.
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
  std::shared_ptr<Servers> servers_;
  std::string servers_at_;
  bool connecting_ = false;
  std::optional<PendingLogin> waiting_;
  std::unique_ptr<Link> connection_;
  std::unique_ptr<Link> next_;
  std::optional<std::string> entering_;
  std::string world_name_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_APP_SESSION_H_
