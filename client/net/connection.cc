#include "client/net/connection.h"

#include <chrono>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/memory/memory.h"
#include "absl/status/status.h"
#include "absl/strings/str_cat.h"
#include "asio/buffer.hpp"
#include "asio/connect.hpp"
#include "asio/ssl/stream_base.hpp"
#include "asio/write.hpp"

#include "client/net/datagrams.h"

namespace nanommo {

absl::StatusOr<std::unique_ptr<Connection>> Connection::Create(
    const std::string& host, uint16_t port, asio::ssl::context& tls,
    const std::string& token, bool udp) {
  std::unique_ptr<Connection> connection =
      absl::WrapUnique(new Connection(tls, token));
  const absl::Status started = connection->Start(host, port, token, udp);
  if (!started.ok()) {
    return started;
  }
  return connection;
}

Connection::Connection(asio::ssl::context& tls, const std::string& token)
    : stream_(io_, tls), udp_socket_(io_), hello_timer_(io_), token_(token) {}

absl::Status Connection::Start(const std::string& host, uint16_t port,
                               const std::string& token, bool udp) {
  asio::ip::tcp::resolver resolver(io_);
  std::error_code error;
  // The servers listen on IPv4.
  const asio::ip::tcp::resolver::results_type endpoints =
      resolver.resolve(asio::ip::tcp::v4(), host, std::to_string(port), error);
  if (!error) {
    asio::connect(stream_.lowest_layer(), endpoints, error);
  }
  if (error) {
    return absl::UnavailableError(absl::StrCat(
        "couldn't connect to ", host, ":", port, ": ", error.message()));
  }
  std::error_code ignored;
  stream_.lowest_layer().set_option(asio::ip::tcp::no_delay(true), ignored);
  if (absl::Status expected = ExpectName(stream_, host); !expected.ok()) {
    return expected;
  }
  stream_.handshake(asio::ssl::stream_base::client, error);
  if (error) {
    return absl::UnavailableError(
        absl::StrCat("couldn't shake hands with the world: ",
                     HandshakeError(stream_, host, error)));
  }
  protocol::Hello hello;
  hello.set_token(token);
  hello.set_changes(true);
  hello.set_drops(true);
  asio::write(stream_, asio::buffer(Frame(hello)), error);
  if (error) {
    return absl::UnavailableError(
        absl::StrCat("couldn't say hello to the server: ", error.message()));
  }
  Read();
  if (udp) {
    const asio::ip::tcp::endpoint server =
        stream_.lowest_layer().remote_endpoint(error);
    if (!error) {
      udp_socket_.connect({server.address(), server.port()}, error);
    }
    if (error) {
      return absl::UnavailableError(absl::StrCat(
          "couldn't reach the server over UDP: ", error.message()));
    }
    udp_socket_.non_blocking(true, error);
    HelloOverUdp();
  }
  return absl::OkStatus();
}

void Connection::Poll() {
  io_.poll();
  if (!udp_socket_.is_open()) {
    return;
  }
  TakeDatagrams(udp_socket_, datagram_, [this](std::string_view datagram) {
    protocol::World part;
    if (part.ParseFromArray(datagram.data(),
                            static_cast<int>(datagram.size()))) {
      udp_worlds_ = true;
      traffic_.bytes_in += datagram.size();
      ++traffic_.messages_in;
      inbox_.Add(part);
    }
  });
}

void Connection::Send(const protocol::Input& input) {
  if (!connected_) {
    return;
  }
  std::error_code error;
  const std::string frame = Frame(input);
  asio::write(stream_, asio::buffer(frame), error);
  if (error) {
    connected_ = false;
    return;
  }
  traffic_.bytes_out += frame.size();
  ++traffic_.messages_out;
}

Traffic Connection::traffic() const {
  Traffic traffic = traffic_;
  traffic.udp = udp_worlds_;
  return traffic;
}

void Connection::Read() {
  stream_.async_read_some(asio::buffer(buffer_),
                          [this](std::error_code error, std::size_t size) {
                            if (error) {
                              connected_ = false;
                              return;
                            }
                            reader_.Append({buffer_.data(), size});
                            traffic_.bytes_in += size;
                            while (const auto message = reader_.Next()) {
                              ++traffic_.messages_in;
                              if (!inbox_.Take(*message).ok()) {
                                connected_ = false;
                                return;
                              }
                            }
                            if (!reader_.status().ok()) {
                              connected_ = false;
                              return;
                            }
                            Read();
                          });
}

void Connection::HelloOverUdp() {
  if (udp_worlds_) {
    return;
  }
  protocol::Hello hello;
  hello.set_token(token_);
  std::error_code ignored;
  udp_socket_.send(asio::buffer(hello.SerializeAsString()), 0, ignored);
  hello_timer_.expires_after(std::chrono::milliseconds(250));
  hello_timer_.async_wait([this](std::error_code error) {
    if (!error) {
      HelloOverUdp();
    }
  });
}

}  // namespace nanommo
