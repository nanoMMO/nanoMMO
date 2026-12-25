#include "client/platform/args.h"

#include <array>
#include <optional>
#include <string>

#include "gtest/gtest.h"

namespace {
using nanommo::Args;

TEST(Args, ACommandLineWithoutWordsNamesNoHostAndUsesUdp) {
  EXPECT_EQ(nanommo::ArgsFromCommandLine({}),
            (Args{.host = std::nullopt, .udp = true, .offline = false}));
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
  EXPECT_EQ(args.host, std::nullopt);
}

TEST(Args, ACommandLinesPackComesFirstAndTheRestAsWithout) {
  const std::array offline = {"--pack", "content.pack", "--offline"};
  const Args packed = nanommo::ArgsFromCommandLine(offline);
  EXPECT_EQ(packed.pack, "content.pack");
  EXPECT_TRUE(packed.offline);
  const std::array host = {"--pack", "/tmp/content.pack", "192.168.1.20",
                           "tcp"};
  EXPECT_EQ(
      nanommo::ArgsFromCommandLine(host),
      (Args{
          .host = "192.168.1.20", .udp = false, .pack = "/tmp/content.pack"}));
  const std::array alone = {"--pack"};
  EXPECT_EQ(nanommo::ArgsFromCommandLine(alone).pack, std::nullopt);
}

TEST(Args, ACommandLinesViewIsAFolderToWatchAndACreature) {
  const std::array named = {"--view", "data", "Woolly Mammoth"};
  EXPECT_EQ(nanommo::ArgsFromCommandLine(named),
            (Args{.offline = true, .watch = "data", .view = "Woolly Mammoth"}));
  const std::array first = {"--view", "data"};
  EXPECT_EQ(nanommo::ArgsFromCommandLine(first),
            (Args{.offline = true, .watch = "data", .view = ""}));
  const std::array watch = {"--watch", "data"};
  EXPECT_EQ(nanommo::ArgsFromCommandLine(watch).view, std::nullopt);
}

TEST(Args, AnIntentWithoutExtrasNamesNoHostAndUsesUdp) {
  EXPECT_EQ(nanommo::ArgsFromExtras(std::nullopt, std::nullopt, false),
            (Args{.host = std::nullopt, .udp = true, .offline = false}));
}

TEST(Args, AnIntentsExtrasAreTheHostTheTransportAndOffline) {
  EXPECT_EQ(nanommo::ArgsFromExtras("192.168.1.20", "tcp", false),
            (Args{.host = "192.168.1.20", .udp = false}));
  EXPECT_EQ(nanommo::ArgsFromExtras("192.168.1.20", "udp", false),
            (Args{.host = "192.168.1.20", .udp = true}));
  EXPECT_EQ(nanommo::ArgsFromExtras(std::nullopt, std::nullopt, true),
            (Args{.host = std::nullopt, .udp = true, .offline = true}));
}

}  // namespace
