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

/// A login on hold until the player accepts the server's CA.
struct PendingLogin {
  protocol::LoginRequest request;
  std::string address;
  ServerAuthority learned;
};

// States, and what moves between them:
//
//   login --token in LoginReply--> entering --cover opaque, Enter()--> in world
//     ^                               |                                   |
//     +-------- connect failed -------+                                   |
//     +-------- LogOut(), Lost() -----------------------------------------+
//
//   in world --Move--> moving --next_ has sent the own player--> in world
//                        |
//                        +--Lost()--> login
//
//   login     connection_ is null. LogIn() draws the LoginScreen.
//   entering  entering_ holds the token. The loading screen fades in.
//   in world  connection_ is set.
//   moving    next_ connects to the next instance while connection_ stays.
//
// StartOffline() goes from login to entering without a server.

/// Login, connection to a world and travel between its instances.
class Session {
 public:
  Session(const Args& args, LoginScreen& login_screen, Loading& loading);

  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;

  /// Runs the callbacks of finished login and travel requests.
  void RunQueued() { queue_.Run(); }

  /// nullptr in the login screen.
  Link* connection() const { return connection_.get(); }

  /// A token was received and the loading screen isn't opaque yet.
  bool entering() const { return entering_.has_value(); }

  /// Travel to another instance, or a request in flight.
  bool moving() const { return next_ != nullptr || connecting_; }

  bool offline() const { return offline_; }

  const std::string& world_name() const { return world_name_; }

  /// Blocks while connecting.
  void Enter(const Content& content);

  /// Returns true in the frame that switches to another instance.
  bool Poll();

  /// Draws the login screen. Stores the address in settings after a login.
  void LogIn(ServerSettings& settings);

  /// Enters a local world without a login.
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
