#include "client/args.h"

#include <array>
#include <optional>
#include <string>

#include "gtest/gtest.h"

namespace {

using nanommo::Args;

TEST(Args, ACommandLineWithoutWordsIsThisComputerOverUdp) {
  EXPECT_EQ(nanommo::ArgsFromCommandLine({}),
            (Args{.host = "localhost", .udp = true, .offline = false}));
}

TEST(Args, ACommandLinesFirstWordIsTheHostAndItsSecondTheTransport) {
  const std::array host = {"play.example.com"};
  EXPECT_EQ(nanommo::ArgsFromCommandLine(host),
            (Args{.host = "play.example.com", .udp = true}));
  const std::array tcp = {"play.example.com", "tcp"};
  EXPECT_EQ(nanommo::ArgsFromCommandLine(tcp),
            (Args{.host = "play.example.com", .udp = false}));
  const std::array udp = {"192.168.1.20", "udp"};
  EXPECT_EQ(nanommo::ArgsFromCommandLine(udp),
            (Args{.host = "192.168.1.20", .udp = true}));
}

TEST(Args, ACommandLinesOfflineNamesNoHost) {
  const std::array offline = {"--offline"};
  const Args args = nanommo::ArgsFromCommandLine(offline);
  EXPECT_TRUE(args.offline);
  EXPECT_EQ(args.host, "localhost");
}

TEST(Args, AnIntentWithoutExtrasIsTheEmulatorsComputerOverUdp) {
  EXPECT_EQ(nanommo::ArgsFromExtras(std::nullopt, std::nullopt, false),
            (Args{.host = "10.0.2.2", .udp = true, .offline = false}));
}

TEST(Args, AnIntentsExtrasAreTheHostTheTransportAndOffline) {
  EXPECT_EQ(nanommo::ArgsFromExtras("192.168.1.20", "tcp", false),
            (Args{.host = "192.168.1.20", .udp = false}));
  EXPECT_EQ(nanommo::ArgsFromExtras("192.168.1.20", "udp", false),
            (Args{.host = "192.168.1.20", .udp = true}));
  // Offline keeps the host it would have had, and plays without it.
  EXPECT_EQ(nanommo::ArgsFromExtras(std::nullopt, std::nullopt, true),
            (Args{.host = "10.0.2.2", .udp = true, .offline = true}));
}

}  // namespace
