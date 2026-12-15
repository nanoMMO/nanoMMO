#include "server/net/listen.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <system_error>
#include <vector>

#include "absl/status/status.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "asio/io_context.hpp"
#include "asio/ip/tcp.hpp"
#include "asio/ip/udp.hpp"
#include "gtest/gtest.h"

namespace {

// A port someone else has for UDP, and that's free for TCP, the way Docker's
// DNS can have the one the system gives a server's TCP. The system picks a
// free TCP port, and the socket takes its number for UDP.
asio::ip::udp::socket TakenForUdp(asio::io_context& io) {
  for (;;) {
    asio::ip::tcp::acceptor tcp(io, {asio::ip::tcp::v4(), 0});
    const uint16_t port = tcp.local_endpoint().port();
    tcp.close();
    asio::ip::udp::socket udp(io, asio::ip::udp::v4());
    std::error_code error;
    udp.bind({asio::ip::udp::v4(), port}, error);
    if (!error) {
      return udp;
    }
  }
}

// The ports a server on port 0 tries, as Server::Start asks for them, since
// the number the system gives TCP can be one taken for UDP, now and then on
// Windows as in Docker.
TEST(ListenAndBind, ListensAndBindsOnePortForPortZero) {
  asio::io_context io;
  asio::ip::tcp::acceptor acceptor(io);
  asio::ip::udp::socket socket(io);
  const std::vector<uint16_t> ports = nanommo::PortsToTry(0);
  const absl::Status status = nanommo::ListenAndBind(acceptor, socket, ports);
  ASSERT_TRUE(status.ok()) << status;
  EXPECT_NE(acceptor.local_endpoint().port(), 0);
  EXPECT_EQ(socket.local_endpoint().port(), acceptor.local_endpoint().port());
}

TEST(ListenAndBind, NamesAPortTakenForUdp) {
  asio::io_context io;
  const asio::ip::udp::socket taken = TakenForUdp(io);
  const uint16_t port = taken.local_endpoint().port();
  asio::ip::tcp::acceptor acceptor(io);
  asio::ip::udp::socket socket(io);
  const std::array<uint16_t, 1> ports = {port};
  const absl::Status status = nanommo::ListenAndBind(acceptor, socket, ports);
  EXPECT_EQ(status.code(), absl::StatusCode::kUnavailable);
  EXPECT_TRUE(absl::StrContains(
      status.message(), absl::StrCat("couldn't bind UDP port ", port, ":")))
      << status;
  // And it let go of the port's TCP.
  EXPECT_FALSE(acceptor.is_open());
  EXPECT_FALSE(socket.is_open());
}

// What a server on port 0 does when the system gives its TCP a port taken for
// UDP: it tries the next, and listens and binds there.
TEST(ListenAndBind, MovesOnFromAPortTakenForUdp) {
  asio::io_context io;
  const asio::ip::udp::socket taken = TakenForUdp(io);
  const uint16_t port = taken.local_endpoint().port();
  asio::ip::tcp::acceptor acceptor(io);
  asio::ip::udp::socket socket(io);
  std::vector<uint16_t> ports = {port};
  const std::vector<uint16_t> others = nanommo::PortsToTry(0);
  ports.insert(ports.end(), others.begin(), others.end());
  const absl::Status status = nanommo::ListenAndBind(acceptor, socket, ports);
  ASSERT_TRUE(status.ok()) << status;
  EXPECT_NE(acceptor.local_endpoint().port(), port);
  EXPECT_EQ(socket.local_endpoint().port(), acceptor.local_endpoint().port());
}

TEST(PortsToTry, TriesAGivenPortAlone) {
  EXPECT_EQ(nanommo::PortsToTry(7777), std::vector<uint16_t>{7777});
}

// The system's pick first, and then ports at random from the dynamic range,
// since asking the system again can hand out the next number, in the block
// Windows reserves for UDP.
TEST(PortsToTry, TriesTheSystemsPickAndThenOthersAtRandom) {
  const std::vector<uint16_t> ports = nanommo::PortsToTry(0);
  ASSERT_GT(ports.size(), 1u);
  EXPECT_EQ(ports.front(), 0);
  for (std::size_t i = 1; i < ports.size(); ++i) {
    EXPECT_GE(ports[i], 49152) << i;
  }
}

}  // namespace
