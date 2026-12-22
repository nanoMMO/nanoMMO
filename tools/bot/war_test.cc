#include "tools/bot/war.h"

#include <cstddef>
#include <cstdint>
#include <optional>

#include "gtest/gtest.h"

#include "common/protocol/nanommo.pb.h"

namespace {
const nanommo::Side kLeader{.guild = "Red",
                            .enemy = "Blue",
                            .recruits = {"bot3", "bot5"},
                            .leads = true};

nanommo::protocol::Guild Red(bool at_war) {
  nanommo::protocol::Guild guild;
  guild.set_name("Red");
  guild.add_members()->set_name("bot1");
  if (at_war) {
    guild.mutable_war()->set_enemy("Blue");
  }
  return guild;
}

}  // namespace

TEST(War, TheLeaderFoundsTheGuildGoesToWarAndAsksItsSideIn) {
  std::size_t next = 0;
  const std::optional<nanommo::protocol::GuildAction> founds =
      nanommo::Enlist(kLeader, {}, next);
  ASSERT_TRUE(founds);
  EXPECT_EQ(founds->create(), "Red");
  const std::optional<nanommo::protocol::GuildAction> asks =
      nanommo::Enlist(kLeader, Red(false), next);
  ASSERT_TRUE(asks);
  EXPECT_EQ(asks->war(), "Blue");

  nanommo::protocol::Guild red = Red(true);
  EXPECT_EQ(nanommo::Enlist(kLeader, red, next)->invite(), "bot3");
  EXPECT_EQ(nanommo::Enlist(kLeader, red, next)->invite(), "bot5");
  red.add_members()->set_name("bot5");
  EXPECT_EQ(nanommo::Enlist(kLeader, red, next)->invite(), "bot3");
  EXPECT_EQ(nanommo::Enlist(kLeader, red, next)->invite(), "bot3");
  red.add_members()->set_name("bot3");
  EXPECT_FALSE(nanommo::Enlist(kLeader, red, next));
}

TEST(War, ALeaderWithNobodyElseOnItsSideStillGoesToWar) {
  const nanommo::Side alone{.guild = "Red", .enemy = "Blue", .leads = true};
  std::size_t next = 0;
  EXPECT_EQ(nanommo::Enlist(alone, {}, next)->create(), "Red");
  EXPECT_EQ(nanommo::Enlist(alone, Red(false), next)->war(), "Blue");
  EXPECT_FALSE(nanommo::Enlist(alone, Red(true), next));
}

TEST(War, AnEnemyFarOffIsLeftAlone) {
  nanommo::protocol::World seen;
  nanommo::protocol::Player& enemy = *seen.add_players();
  enemy.set_id(7);
  enemy.set_guild("Blue");
  enemy.set_drawn_x(12.0f);
  EXPECT_EQ(nanommo::NearestEnemy(kLeader, seen, 0.0f, 0.0f, 11.0f), 0u);
  EXPECT_EQ(nanommo::NearestEnemy(kLeader, seen, 0.0f, 0.0f, 13.0f), 7u);
}

TEST(War, HearsTheGuildThatAsksItsOwnToWar) {
  nanommo::protocol::Chat line;
  EXPECT_EQ(nanommo::AsksToWar(line), "");
  line.mutable_message()->set_text(
      "$0 asks $1 to war. Your leader types /war $0 to say yes.");
  line.mutable_message()->add_args()->set_name("Blue");
  line.mutable_message()->add_args()->set_name("Red");
  EXPECT_EQ(nanommo::AsksToWar(line), "Blue");
  line.mutable_message()->set_text("$0 and $1 are at war, for $2 minutes.");
  EXPECT_EQ(nanommo::AsksToWar(line), "");
}

TEST(War, TheRestWaitToBeAskedIn) {
  std::size_t next = 0;
  EXPECT_FALSE(nanommo::Enlist({.guild = "Red", .enemy = "Blue"}, {}, next));
}

TEST(War, GoesForTheNearestEnemyAlive) {
  nanommo::protocol::World seen;
  const auto player = [&](uint32_t id, const char* guild, float x,
                          bool dead = false) {
    nanommo::protocol::Player* added = seen.add_players();
    added->set_id(id);
    added->set_guild(guild);
    added->set_drawn_x(x);
    added->set_motion(dead ? nanommo::protocol::MOTION_DEAD
                           : nanommo::protocol::MOTION_IDLE);
  };
  player(1, "Red", 0.0f);
  player(2, "Red", 1.0f);
  player(3, "", 2.0f);
  player(4, "Ash Hounds", 3.0f);
  player(5, "Blue", 4.0f, true);
  player(6, "Blue", -9.0f);
  player(7, "Blue", 8.0f);

  EXPECT_EQ(nanommo::NearestEnemy(kLeader, seen, 0.0f, 0.0f), 7u);
  EXPECT_EQ(nanommo::NearestEnemy(kLeader, seen, -20.0f, 0.0f), 6u);
  EXPECT_EQ(nanommo::NearestEnemy({.guild = "Blue", .enemy = "Red"}, seen, 0.0f,
                                  0.0f),
            1u);
}
