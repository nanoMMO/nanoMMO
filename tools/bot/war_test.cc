#include "tools/bot/war.h"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "gtest/gtest.h"

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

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

namespace {
constexpr nanommo::Place kMiddle = nanommo::Battlefield::kMiddle;

std::chrono::system_clock::time_point Into(std::chrono::seconds wave) {
  return std::chrono::system_clock::time_point(
      nanommo::Battlefield::kWave * 1000 + wave);
}

nanommo::protocol::World WithBlueAt(nanommo::Place at) {
  nanommo::protocol::World seen;
  nanommo::protocol::Player& player = *seen.add_players();
  player.set_id(9);
  player.set_guild("Blue");
  player.set_drawn_x(at.x);
  player.set_drawn_z(at.z);
  return seen;
}
}  // namespace

TEST(War, TheCampsOfTwoGuildsFaceEachOther) {
  const nanommo::Side blue{.guild = "Blue", .enemy = "Red"};
  for (uint32_t i = 0; i < 40; ++i) {
    const nanommo::Place red = nanommo::CampOf(kLeader, i);
    const nanommo::Place other = nanommo::CampOf(blue, i);
    EXPECT_GT(red.x - kMiddle.x, 10.0f);
    EXPECT_LT(other.x - kMiddle.x, -10.0f);
    EXPECT_LT(std::hypot(red.x - kMiddle.x, red.z - kMiddle.z),
              nanommo::Battlefield::kReach - 1.0f);
  }
}

TEST(War, TheGuildsGatherAndThenCharge) {
  const nanommo::protocol::World alone;
  const nanommo::Place camp =
      nanommo::PostOf(kLeader, 3, Into(std::chrono::seconds(2)));
  const auto gathering = nanommo::NextSortie(kLeader, alone, camp, 3,
                                             Into(std::chrono::seconds(2)));
  EXPECT_EQ(gathering.enemy, 0u);
  EXPECT_FLOAT_EQ(gathering.to.x, camp.x);
  const auto charging = nanommo::NextSortie(kLeader, alone, camp, 3,
                                            Into(std::chrono::seconds(30)));
  EXPECT_FLOAT_EQ(charging.to.x, kMiddle.x);
  const auto fight = nanommo::NextSortie(kLeader, WithBlueAt(kMiddle), camp, 3,
                                         Into(std::chrono::seconds(30)));
  EXPECT_EQ(fight.enemy, 9u);
}

TEST(War, ABotMovesAboutItsCampWhileItGathers) {
  for (uint32_t number = 0; number < 10; ++number) {
    int places = 1;
    nanommo::Place last = nanommo::PostOf(kLeader, number, Into({}));
    for (std::chrono::seconds into{1}; into < nanommo::Battlefield::kGather;
         ++into) {
      const nanommo::Place now = nanommo::PostOf(kLeader, number, Into(into));
      places += std::hypot(now.x - last.x, now.z - last.z) > 1.5f ? 1 : 0;
      last = now;
    }
    EXPECT_GE(places, 3) << "bot " << number;
  }
}

TEST(War, EnemiesPassEachOtherInTheTown) {
  const auto now = Into(std::chrono::seconds(30));
  const auto sortie =
      nanommo::NextSortie(kLeader, WithBlueAt({.x = 1.0f, .z = 0.0f}),
                          {.x = 0.0f, .z = 0.0f}, 3, now);
  EXPECT_EQ(sortie.enemy, 0u);
  EXPECT_FLOAT_EQ(sortie.to.x, nanommo::PostOf(kLeader, 3, now).x);
}
