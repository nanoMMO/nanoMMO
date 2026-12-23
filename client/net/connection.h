#ifndef NANOMMO_CLIENT_NET_CONNECTION_H_
#define NANOMMO_CLIENT_NET_CONNECTION_H_

#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "asio/io_context.hpp"
#include "asio/ip/tcp.hpp"
#include "asio/ip/udp.hpp"
#include "asio/ssl/context.hpp"
#include "asio/steady_timer.hpp"

#include "client/net/inbox.h"
#include "client/net/link.h"
#include "common/protocol/framing.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/tls.h"

namespace nanommo {

/// Link to a world server. TLS carries the input and the messages that have to
/// arrive. World snapshots switch to UDP once a datagram gets through.
///
/// ```
/// main loop          worker thread           login server       world server
///     |                    |                  TLS :7778     TLS, UDP :7777
///     |--Servers::Ask----->|--LoginRequest-------->|                |
///     |<--LoginReply-------|<--token, worlds-------|                |
///     |                                                             |
///     |--Create()  TCP connect, TLS handshake, Hello{token}-------->|
///     |<--World snapshots over TLS----------------------------------|
///     |--Hello{token} datagram, 4 a second------------------------->|
///     |<--World snapshots as datagrams------------------------------|
///     |<--inventory, chat, events, ... over TLS---------------------|
///     |--Input over TLS, 20 a second------------------------------->|
/// ```
///
/// Create() blocks, behind the loading screen or on a worker thread. Poll()
/// then runs the io_context and reads the UDP socket on the main loop.
class Connection final : public Link {
 public:
  static absl::StatusOr<std::unique_ptr<Connection>> Create(
      const std::string& host, uint16_t port, asio::ssl::context& tls,
      const std::string& token, bool udp);

  Connection(const Connection&) = delete;
  Connection& operator=(const Connection&) = delete;

  void Poll() override;
  void Send(const protocol::Input& input) override;
  bool connected() const override { return connected_; }
  Traffic traffic() const override;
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
  const SeenDrops& drops() const override { return inbox_.drops(); }
  std::vector<SeenDrops::Taken> TakeTaken() override {
    return inbox_.TakeTaken();
  }
  std::vector<protocol::Event> TakeEvents() override {
    return inbox_.TakeEvents();
  }
  std::optional<protocol::GuildInvite> TakeInvite() override {
    return inbox_.TakeInvite();
  }

 private:
  Connection(asio::ssl::context& tls, const std::string& token);

  absl::Status Start(const std::string& host, uint16_t port,
                     const std::string& token, bool udp);
  void Read();
  void HelloOverUdp();

  asio::io_context io_;
  TlsStream stream_;
  asio::ip::udp::socket udp_socket_;
  asio::steady_timer hello_timer_;
  std::string token_;
  std::array<char, 4096> buffer_;
  std::array<char, 2048> datagram_;
  FrameReader reader_;
  Inbox inbox_;
  bool udp_worlds_ = false;
  Traffic traffic_;
  bool connected_ = true;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_CONNECTION_H_
