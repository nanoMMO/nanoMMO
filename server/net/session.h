#ifndef NANOMMO_SERVER_NET_SESSION_H_
#define NANOMMO_SERVER_NET_SESSION_H_

#include <array>
#include <cstddef>
#include <deque>
#include <functional>
#include <memory>
#include <string>

#include "asio/ip/tcp.hpp"
#include "asio/ssl/context.hpp"

#include "common/protocol/framing.h"
#include "common/protocol/tls.h"

namespace nanommo {

class Session : public std::enable_shared_from_this<Session> {
 public:
  using OnMessage = std::function<void(Session&, const std::string&)>;
  using OnClose = std::function<void()>;
  using OnFull = std::function<void()>;

  static constexpr std::size_t kMostWaiting = 1024 * 1024;

  Session(asio::ip::tcp::socket socket, asio::ssl::context& tls,
          OnMessage on_message, OnClose on_close, OnFull on_full = {});

  /// TLS handshake, then the read loop.
  void Start();

  void Send(std::string bytes);

  void Send(std::shared_ptr<const std::string> shared, std::string own);

  void Close();
  bool closed() const { return closed_; }

  /// Keeps the messages that follow until Resume(), for on_message to call.
  void Pause() { paused_ = true; }
  void Resume();

 private:
  struct Outgoing {
    std::string head;
    std::shared_ptr<const std::string> shared;
    std::string tail;

    std::size_t size() const {
      return head.size() + (shared ? shared->size() : 0) + tail.size();
    }
  };

  void Read();
  /// Hands over the messages read, then reads on.
  void Drain();
  void Send(Outgoing outgoing);
  void Write();

  TlsStream stream_;
  OnMessage on_message_;
  OnClose on_close_;
  OnFull on_full_;
  std::array<char, 4096> buffer_;
  FrameReader reader_;
  std::deque<Outgoing> outbox_;
  std::size_t waiting_ = 0;
  bool closed_ = false;
  bool paused_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_SESSION_H_
