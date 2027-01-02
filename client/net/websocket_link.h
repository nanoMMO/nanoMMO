#ifndef NANOMMO_CLIENT_NET_WEBSOCKET_LINK_H_
#define NANOMMO_CLIENT_NET_WEBSOCKET_LINK_H_

#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <emscripten/websocket.h>
#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "client/net/inbox.h"
#include "client/net/link.h"
#include "common/protocol/framing.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Browser WebSocket to the gateway.
class WebSocket {
 public:
  /// Returns before it's open, see state().
  static absl::StatusOr<std::unique_ptr<WebSocket>> Open(
      const std::string& url);

  WebSocket(const WebSocket&) = delete;
  WebSocket& operator=(const WebSocket&) = delete;
  ~WebSocket();

  absl::Status Send(std::string_view bytes);

  /// Bytes received since the last call.
  std::string Take();

  enum class State { kConnecting, kOpen, kClosed };
  /// kClosed too if it doesn't open in time.
  State state() const;

 private:
  explicit WebSocket(EMSCRIPTEN_WEBSOCKET_T socket);

  static bool OnOpen(int type, const EmscriptenWebSocketOpenEvent* event,
                     void* self);
  static bool OnMessage(int type, const EmscriptenWebSocketMessageEvent* event,
                        void* self);
  static bool OnError(int type, const EmscriptenWebSocketErrorEvent* event,
                      void* self);
  static bool OnClose(int type, const EmscriptenWebSocketCloseEvent* event,
                      void* self);

  EMSCRIPTEN_WEBSOCKET_T socket_;
  /// Milliseconds.
  double created_at_;
  bool opened_ = false;
  bool closed_ = false;
  std::string received_;
};

/// One request to the login server on a separate socket.
class LoginOverWebSocket {
 public:
  LoginOverWebSocket(std::string url, const protocol::LoginRequest& request);

  /// nullopt until the reply or an error.
  std::optional<absl::StatusOr<protocol::LoginReply>> Poll();

 private:
  std::string url_;
  absl::StatusOr<std::unique_ptr<WebSocket>> socket_;
  /// Empty once it's sent.
  std::string request_;
  double sent_at_ = 0.0;
  FrameReader reader_;
};

/// Framed like the TLS stream, which also carries the snapshots here.
class WebSocketLink final : public Link {
 public:
  /// Returns before it's open. The first Poll() after that says hello.
  static absl::StatusOr<std::unique_ptr<WebSocketLink>> Open(
      const std::string& url, const std::string& token);

  void Poll() override;
  void Send(const protocol::Input& input) override;
  bool connected() const override { return connected_; }
  const protocol::World& world() const override { return inbox_.world(); }
  const std::deque<protocol::Chat>& chat() const override {
    return inbox_.chat();
  }
  void KeepChat(const std::deque<protocol::Chat>& earlier) override {
    inbox_.KeepChat(earlier);
  }
  void TellSeen(protocol::Input& input) const override {
    inbox_.TellSeen(input);
  }
  const std::optional<protocol::Move>& move() const override {
    return inbox_.move();
  }
  const protocol::Inventory& inventory() const override {
    return inbox_.inventory();
  }
  const protocol::Quests& quests() const override { return inbox_.quests(); }
  const protocol::Guild& guild() const override { return inbox_.guild(); }
  const protocol::Trade& trade() const override { return inbox_.trade(); }
  const protocol::Duel& duel() const override { return inbox_.duel(); }
  const protocol::Party& party() const override { return inbox_.party(); }
  const protocol::Friends& friends() const override { return inbox_.friends(); }
  const SeenDrops& drops() const override { return inbox_.drops(); }
  std::vector<SeenDrops::Taken> TakeTaken() override {
    return inbox_.TakeTaken();
  }
  const SeenHarvests& harvests() const override { return inbox_.harvests(); }
  std::vector<protocol::Event> TakeEvents() override {
    return inbox_.TakeEvents();
  }
  std::optional<protocol::GuildInvite> TakeInvite() override {
    return inbox_.TakeInvite();
  }

 private:
  WebSocketLink(std::unique_ptr<WebSocket> socket, std::string hello)
      : socket_(std::move(socket)), hello_(std::move(hello)) {}

  std::unique_ptr<WebSocket> socket_;
  /// Empty once it's sent.
  std::string hello_;
  FrameReader reader_;
  Inbox inbox_;
  bool connected_ = true;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_WEBSOCKET_LINK_H_
