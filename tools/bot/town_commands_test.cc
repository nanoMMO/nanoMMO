#include "tools/bot/town_commands.h"

#include <chrono>
#include <string>
#include <vector>

#include "gtest/gtest.h"

namespace {

TEST(TownCommands, WaitsForLoginOnceWithoutBlockingTheKeeperOrOtherPlayers) {
  nanommo::TownCommands lines;
  using Command = nanommo::TownCommands::Command;
  const auto start = nanommo::TownCommands::Clock::now();
  lines.Add("New hunt", start);
  lines.Add("New weather rain", start);
  lines.Add("Old say hi", start);
  lines.Add("New stroll", start);
  lines.Add("Absent duel", start);
  std::vector<std::string> sent;
  std::vector<std::string> expired;
  const auto tick = [&](int seconds) {
    lines.Drain(
        start + std::chrono::seconds(seconds),
        [seconds](const Command& c) {
          return c.global() || c.who == "Old" ||
                 (seconds >= 12 && c.who == "New");
        },
        [&](const Command& c) { sent.push_back(c.action + c.word); },
        [&](const Command& c) { expired.push_back(c.who); });
  };
  tick(1);
  tick(10);
  EXPECT_EQ(sent, (std::vector<std::string>{"weatherrain", "sayhi"}));
  tick(12);
  tick(13);
  tick(120);
  EXPECT_EQ(sent, (std::vector<std::string>{"weatherrain", "sayhi", "hunt",
                                            "stroll"}));
  EXPECT_EQ(expired, (std::vector<std::string>{"Absent"}));
}

}  // namespace
