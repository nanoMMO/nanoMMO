#include "server/net/session.h"

#include <array>
#include <string>
#include <utility>

#include "asio/buffer.hpp"
#include "asio/ssl/stream_base.hpp"
#include "asio/write.hpp"
#include "tracy/Tracy.hpp"

namespace nanommo {

Session::Session(asio::ip::tcp::socket socket, asio::ssl::context& tls,
                 OnMessage on_message, OnClose on_close, OnFull on_full)
    : stream_(std::move(socket), tls),
      on_message_(std::move(on_message)),
      on_close_(std::move(on_close)),
      on_full_(std::move(on_full)) {
  // Disable Nagle's algorithm, so that small messages go out at once.
  std::error_code ignored;
  stream_.lowest_layer().set_option(asio::ip::tcp::no_delay(true), ignored);
}

void Session::Start() {
  stream_.async_handshake(asio::ssl::stream_base::server,
                          [self = shared_from_this()](std::error_code error) {
                            if (error) {
                              self->Close();
                              return;
                            }
                            self->Read();
                          });
}

void Session::Read() {
  // The captured self keeps the session alive until the read completes.
  stream_.async_read_some(
      asio::buffer(buffer_),
      [self = shared_from_this()](std::error_code error, std::size_t size) {
        if (error) {
          self->Close();
          return;
        }
        self->reader_.Append({self->buffer_.data(), size});
        self->Drain();
      });
}

void Session::Drain() {
  while (!paused_) {
    const auto message = reader_.Next();
    if (!message) {
      break;
    }
    on_message_(*this, *message);
    if (closed_) {
      return;
    }
  }
  if (!reader_.status().ok()) {
    Close();
    return;
  }
  if (!paused_) {
    Read();
  }
}

void Session::Resume() {
  if (!paused_ || closed_) {
    return;
  }
  paused_ = false;
  Drain();
}

void Session::Send(std::string bytes) {
  Send(Outgoing{std::move(bytes), nullptr, {}});
}

void Session::Send(std::shared_ptr<const std::string> shared, std::string own) {
  const std::size_t size = shared->size() + own.size();
  Send(Outgoing{Header(size), std::move(shared), std::move(own)});
}

void Session::Send(Outgoing outgoing) {
  ZoneScoped;
  if (closed_ || waiting_ > kMostWaiting) {
    return;
  }
  waiting_ += outgoing.size();
  if (waiting_ > kMostWaiting) {
    if (on_full_) {
      on_full_();
    }
    std::error_code ignored;
    stream_.lowest_layer().close(ignored);
    return;
  }
  outbox_.push_back(std::move(outgoing));
  // One write at a time. The completion handler sends what queued up.
  if (outbox_.size() == 1) {
    Write();
  }
}

void Session::Write() {
  const Outgoing& next = outbox_.front();
  const std::array buffers{
      asio::buffer(next.head),
      next.shared ? asio::buffer(*next.shared) : asio::const_buffer(),
      asio::buffer(next.tail)};
  asio::async_write(
      stream_, buffers,
      [self = shared_from_this()](std::error_code error, std::size_t) {
        if (error) {
          self->Close();
          return;
        }
        self->waiting_ -= self->outbox_.front().size();
        self->outbox_.pop_front();
        if (!self->outbox_.empty()) {
          self->Write();
        }
      });
}

void Session::Close() {
  if (closed_) {
    return;
  }
  closed_ = true;
  std::error_code ignored;
  stream_.lowest_layer().close(ignored);
  on_close_();
}

}  // namespace nanommo
