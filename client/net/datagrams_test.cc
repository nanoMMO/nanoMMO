#include "client/net/datagrams.h"

#include <array>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include "asio/buffer.hpp"
#include "asio/io_context.hpp"
#include "asio/ip/address_v4.hpp"
#include "asio/ip/udp.hpp"
#include "gtest/gtest.h"

namespace {

class Datagrams : public testing::Test {
 protected:
  Datagrams()
      : receiver_(io_, {asio::ip::address_v4::loopback(), 0}),
        sender_(io_, asio::ip::udp::v4()) {
    receiver_.non_blocking(true);
    sender_.connect(receiver_.local_endpoint());
  }

  void Send(const std::vector<std::string>& datagrams) {
    for (const std::string& datagram : datagrams) {
      const std::size_t before = receiver_.available();
      sender_.send(asio::buffer(datagram));
      for (int tries = 0; tries < 100 && receiver_.available() == before;
           ++tries) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
    }
  }

  std::vector<std::string> Take() {
    std::vector<std::string> taken;
    count_ = nanommo::TakeDatagrams(
        receiver_, room_,
        [&taken](std::string_view datagram) { taken.emplace_back(datagram); });
    return taken;
  }

  asio::io_context io_;
  asio::ip::udp::socket receiver_;
  asio::ip::udp::socket sender_;
  std::array<char, 2048> room_{};
  std::size_t count_ = 0;
};

TEST_F(Datagrams, OneCallTakesAllThatWaitInTheOrderTheyCame) {
  Send({"first", "second", "third", "fourth", "fifth"});

  const std::vector<std::string> taken = Take();

  EXPECT_EQ(taken, (std::vector<std::string>{"first", "second", "third",
                                             "fourth", "fifth"}));
  EXPECT_EQ(count_, 5U);
}

TEST_F(Datagrams, NoneWaitingIsNoneTakenWithoutAWait) {
  const auto before = std::chrono::steady_clock::now();

  const std::vector<std::string> taken = Take();

  EXPECT_TRUE(taken.empty());
  EXPECT_EQ(count_, 0U);
  EXPECT_LT(std::chrono::steady_clock::now() - before,
            std::chrono::milliseconds(100));
}

TEST_F(Datagrams, WhatComesAfterACallWaitsForTheNext) {
  Send({"first"});
  EXPECT_EQ(Take(), std::vector<std::string>{"first"});

  Send({"second", "third"});

  EXPECT_EQ(Take(), (std::vector<std::string>{"second", "third"}));
}

}  // namespace
