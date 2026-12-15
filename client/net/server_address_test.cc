#include "client/net/server_address.h"

#include <string>

#include "absl/status/status.h"
#include "gtest/gtest.h"

namespace {

using nanommo::ParseServerAddress;
using nanommo::ServerAddress;

bool Refused(const std::string& text) {
  return absl::IsInvalidArgument(ParseServerAddress(text).status());
}

}  // namespace

TEST(ServerAddress, TakesANameOrAnAddressWithItsPort) {
  EXPECT_EQ(*ParseServerAddress("192.168.1.20"),
            (ServerAddress{.host = "192.168.1.20", .port = 7778}));
  EXPECT_EQ(*ParseServerAddress("play.example.com:7800"),
            (ServerAddress{.host = "play.example.com", .port = 7800}));
  EXPECT_EQ(*ParseServerAddress("Play.Example.com"),
            (ServerAddress{.host = "play.example.com", .port = 7778}));
  EXPECT_EQ(*ParseServerAddress("localhost:7778"),
            (ServerAddress{.host = "localhost", .port = 7778}));
}

// Written back, it leaves out the login server's own port.
TEST(ServerAddress, WritesItAsItsTyped) {
  EXPECT_EQ(ParseServerAddress("192.168.1.20:7778")->Text(), "192.168.1.20");
  EXPECT_EQ(ParseServerAddress("play.example.com:7800")->Text(),
            "play.example.com:7800");
}

// Each address refused beside one it's taken for.
TEST(ServerAddress, RefusesWhatIsntOne) {
  EXPECT_TRUE(Refused(""));
  EXPECT_FALSE(Refused("a"));

  EXPECT_TRUE(Refused("192.168.1.20 "));
  EXPECT_TRUE(Refused("play example.com"));
  EXPECT_FALSE(Refused("192.168.1.20"));

  EXPECT_TRUE(Refused("192.168.1.20:0"));
  EXPECT_FALSE(Refused("192.168.1.20:1"));
  EXPECT_TRUE(Refused("192.168.1.20:65536"));
  EXPECT_FALSE(Refused("192.168.1.20:65535"));
  EXPECT_TRUE(Refused("192.168.1.20:"));
  EXPECT_TRUE(Refused("192.168.1.20:port"));

  EXPECT_TRUE(Refused("::1"));
  EXPECT_TRUE(Refused("[::1]:7778"));
  EXPECT_TRUE(Refused("fe80::1"));
  EXPECT_FALSE(Refused("127.0.0.1:7778"));

  const std::string longest = std::string(63, 'a') + "." +
                              std::string(63, 'b') + "." +
                              std::string(63, 'c') + "." + std::string(61, 'd');
  ASSERT_EQ(longest.size(), 253u);
  EXPECT_FALSE(Refused(longest));
  EXPECT_TRUE(Refused(longest + "d"));

  EXPECT_TRUE(Refused("../x"));
  EXPECT_TRUE(Refused("c:\\x"));
  EXPECT_TRUE(Refused("a..b"));
  EXPECT_TRUE(Refused(".a"));
  EXPECT_TRUE(Refused("a_b"));
  EXPECT_FALSE(Refused("a-b"));
}
