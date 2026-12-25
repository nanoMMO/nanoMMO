#include "common/protocol/address.h"

#include "asio/ip/address.hpp"
#include "gtest/gtest.h"

namespace nanommo {
namespace {

TEST(Address, TakesTheNameOfAClientFromPrivatePeersAlone) {
  const asio::ip::address gateway = asio::ip::make_address("172.18.0.4");
  const asio::ip::address stranger = asio::ip::make_address("203.0.113.9");
  EXPECT_TRUE(IsPrivate(gateway));
  EXPECT_FALSE(IsPrivate(stranger));

  EXPECT_EQ(Forwarded(gateway, "198.51.100.7").to_string(), "198.51.100.7");
  EXPECT_EQ(Forwarded(gateway, ""), gateway);
  EXPECT_EQ(Forwarded(stranger, "198.51.100.7"), stranger);
}

}  // namespace
}  // namespace nanommo
