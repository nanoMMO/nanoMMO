#include "server/world/wars.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/skills.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "server/testing/test_content.h"
#include "server/world/world.h"

namespace {
constexpr std::chrono::milliseconds kTick(50);

void Wait(nanommo::World& world, std::chrono::milliseconds time) {
  for (std::chrono::milliseconds run{0}; run < time; run += kTick) {
    world.Step(kTick);
  }
}

std::shared_ptr<const nanommo::Content> Swords() {
  return nanommo::testing::With(
      nanommo::testing::Sword(), *nanommo::ParseSkills(R"pb(
        skills {
          id: 1
          name: "Whirlwind"
          level: 1
          effect { cast_ms: 1000 hit_ms: 500 reach: 2.5 damage: 25 all: true }
        }
      )pb"));
}

nanommo::War War() { return {.id = 7, .challenger = 1, .challenged = 2}; }

void SwingAsBobRunsOff(nanommo::World& world) {
  world.Pick(1, 0, 2);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  world.Step(kTick);
  world.SetInput(1, 0.0f, 0.0f, false);
  Wait(world, std::chrono::milliseconds(600));
  world.SetInput(2, 1.0f, 0.0f, true);
  Wait(world, std::chrono::milliseconds(300));
}

}  // namespace

TEST(Wars, MembersOfGuildsAtWarHitEachOther) {
  nanommo::World world(1, nanommo::Terrain(), Swords());
  world.Join(1, {.name = "alice", .guild = 1});
  world.Join(2, {.name = "bob", .guild = 2, .x = 1.0f});

  world.Pick(1, 0, 2);
  EXPECT_EQ(world.players().at(1).target_player, 0u);
  world.wars().Set({War()});
  EXPECT_TRUE(world.Hostile(1, 2));
  EXPECT_TRUE(world.Hostile(2, 1));

  world.Pick(1, 0, 2);
  world.Pick(2, 0, 1);
  EXPECT_EQ(world.players().at(1).target_player, 2u);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  world.SetInput(2, 0.0f, 0.0f, false, true);
  Wait(world, std::chrono::seconds(1));
  EXPECT_EQ(world.players().at(1).health, 100 - 15);
  EXPECT_EQ(world.players().at(2).health, 100 - 15);

  world.wars().Set({});
  EXPECT_FALSE(world.Hostile(1, 2));
  world.Pick(1, 0, 2);
  world.Pick(2, 0, 1);
  EXPECT_EQ(world.players().at(1).target_player, 0u);
  Wait(world, std::chrono::seconds(3));
  EXPECT_EQ(world.players().at(1).health, 100 - 15);
  EXPECT_EQ(world.players().at(2).health, 100 - 15);
}

TEST(Wars, NobodyElseCanHurtAPlayer) {
  nanommo::World world(1, nanommo::Terrain(), Swords());
  world.Join(1, {.name = "alice", .guild = 1, .skills = {1}});
  world.Join(2, {.name = "bob", .guild = 2, .x = 1.0f});
  world.Join(3, {.name = "carol", .guild = 1, .x = -1.0f});
  world.Join(4, {.name = "dave", .guild = 3, .z = 1.0f, .skills = {1}});
  world.wars().Set({War()});

  world.Pick(3, 0, 1);
  world.Pick(4, 0, 1);
  world.Pick(2, 0, 1);
  EXPECT_EQ(world.players().at(3).target_player, 0u);
  EXPECT_EQ(world.players().at(4).target_player, 0u);
  EXPECT_EQ(world.players().at(2).target_player, 1u);

  world.UseSkill(1, 1);
  world.UseSkill(4, 1);
  Wait(world, std::chrono::seconds(1));
  EXPECT_EQ(world.players().at(2).health, 100 - 25);
  EXPECT_EQ(world.players().at(1).health, 100);
  EXPECT_EQ(world.players().at(3).health, 100);
  EXPECT_EQ(world.players().at(4).health, 100);
}

TEST(Wars, AnEnemysBlowKillsAndCountsForTheirSide) {
  nanommo::World world(1, nanommo::Terrain(), Swords());
  world.Join(1, {.name = "alice", .guild = 1});
  world.Join(2, {.name = "bob", .guild = 2, .x = 1.0f, .health = 10});
  world.wars().Set({War()});
  world.TakeEvents();

  world.Pick(1, 0, 2);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  Wait(world, std::chrono::seconds(1));
  world.SetInput(1, 0.0f, 0.0f, false);
  const nanommo::Player& bob = world.players().at(2);
  EXPECT_EQ(bob.health, 0);
  EXPECT_EQ(bob.motion, nanommo::Motion::kDead);
  EXPECT_GT(bob.respawn, std::chrono::seconds(9));
  int deaths = 0;
  for (const nanommo::Event& event : world.TakeEvents()) {
    deaths += event.kind == nanommo::Event::Kind::kDeath ? 1 : 0;
  }
  EXPECT_EQ(deaths, 1);

  const std::vector<nanommo::WarKill> kills = world.wars().TakeKills();
  ASSERT_EQ(kills.size(), 1u);
  EXPECT_EQ(kills[0].war, 7u);
  EXPECT_EQ(kills[0].killer, 1u);
  EXPECT_EQ(kills[0].victim, 2u);
  EXPECT_EQ(kills[0].guild, 1u);
  EXPECT_TRUE(world.wars().TakeKills().empty());
  EXPECT_EQ(world.players().at(1).experience, 0u);
  EXPECT_TRUE(world.players().at(1).inventory.items().bag().empty());

  Wait(world, nanommo::World::kRespawnTime);
  world.Respawn(2);
  EXPECT_EQ(bob.motion, nanommo::Motion::kIdle);
  EXPECT_EQ(bob.health, 100);
}

TEST(Wars, ADuellistAnEnemyKillsLosesTheDuel) {
  nanommo::World world(1, nanommo::Terrain(), Swords());
  world.Join(1, {.name = "alice", .guild = 1, .health = 10});
  world.Join(2, {.name = "bob", .guild = 2, .x = 1.0f});
  world.Join(3, {.name = "carol", .x = -1.0f});
  world.wars().Set({War()});
  ASSERT_TRUE(world.dueling().Ask(1, "carol").ok());
  ASSERT_TRUE(world.dueling().Answer(3, true).ok());
  Wait(world, nanommo::Duels::kCountdown);
  ASSERT_EQ(world.dueling().Of(1).state(), nanommo::protocol::DUEL_FIGHTING);
  world.TakeNotices();

  world.Pick(2, 0, 1);
  world.SetInput(2, 0.0f, 0.0f, false, true);
  Wait(world, std::chrono::seconds(1));
  EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kDead);
  EXPECT_EQ(world.dueling().Of(3).state(), nanommo::protocol::DUEL_NONE);
  const std::vector<nanommo::Notice> notices = world.TakeNotices();
  ASSERT_EQ(notices.size(), 2u);
  EXPECT_EQ(notices[0].player, 1u);
  EXPECT_EQ(notices[0].text, "carol won the duel.");
  EXPECT_EQ(notices[1].player, 3u);
  EXPECT_EQ(notices[1].text, "You won the duel against alice.");
  const std::vector<nanommo::WarKill> kills = world.wars().TakeKills();
  ASSERT_EQ(kills.size(), 1u);
  EXPECT_EQ(kills[0].killer, 2u);
  EXPECT_EQ(kills[0].guild, 2u);
}

TEST(Wars, ABlowOnAnEnemyIsCheckedWhereTheAttackerSawThem) {
  const auto bob_after = [](std::chrono::milliseconds behind) {
    nanommo::World world(1, nanommo::Terrain(), Swords());
    world.Join(1, {.name = "alice", .guild = 1});
    world.Join(2, {.name = "bob", .guild = 2, .x = 1.0f});
    world.wars().Set({War()});
    world.SetBehind(1, behind);
    SwingAsBobRunsOff(world);
    return world.players().at(2);
  };

  EXPECT_EQ(bob_after(std::chrono::milliseconds(0)).health, 100);
  const nanommo::Player bob = bob_after(std::chrono::milliseconds(150));
  EXPECT_EQ(bob.health, 100 - 15);
  EXPECT_GT(bob.x, 1.6f);
}

TEST(Wars, AVictimScoresOnceEveryFiveMinutes) {
  using std::chrono::minutes;
  using std::chrono::seconds;
  nanommo::Scoring scoring;
  const auto start = std::chrono::steady_clock::now();
  const nanommo::WarKill kill{.war = 7, .killer = 1, .victim = 2, .guild = 1};
  EXPECT_TRUE(scoring.Scores(kill, start));
  EXPECT_FALSE(scoring.Scores(kill, start + minutes(1)));
  EXPECT_FALSE(scoring.Scores({.war = 7, .killer = 3, .victim = 2, .guild = 1},
                              start + minutes(4) + seconds(59)));
  EXPECT_TRUE(scoring.Scores(kill, start + minutes(5)));
  EXPECT_FALSE(scoring.Scores(kill, start + minutes(9)));
  EXPECT_TRUE(scoring.Scores({.war = 7, .killer = 2, .victim = 1, .guild = 2},
                             start + minutes(9)));
  EXPECT_TRUE(scoring.Scores({.war = 8, .killer = 1, .victim = 2, .guild = 1},
                             start + minutes(9)));
}

TEST(Rivals, FactionsFightInCampusMartiusAlone) {
  const int field = nanommo::BattleLand();
  nanommo::World world(1, nanommo::Terrain(), Swords());
  world.Join(1, {.name = "alice", .faction = 1, .land = field});
  world.Join(2, {.name = "bob", .faction = 2, .x = 1.0f, .land = field});
  world.Join(3, {.name = "carol", .faction = 1, .z = 1.0f, .land = field});
  world.Join(4, {.name = "dave", .x = -1.0f, .land = field});

  EXPECT_TRUE(world.Hostile(1, 2));
  EXPECT_TRUE(world.Hostile(2, 3));
  EXPECT_FALSE(world.Hostile(1, 3));
  EXPECT_FALSE(world.Hostile(1, 4));
  EXPECT_FALSE(world.Hostile(4, 2));
  world.Pick(1, 0, 2);
  EXPECT_EQ(world.players().at(1).target_player, 2u);

  nanommo::World meadows(1, nanommo::Terrain(), Swords());
  meadows.Join(1, {.name = "alice", .faction = 1});
  meadows.Join(2, {.name = "bob", .faction = 2, .x = 1.0f});
  EXPECT_FALSE(meadows.Hostile(1, 2));
  meadows.Pick(1, 0, 2);
  EXPECT_EQ(meadows.players().at(1).target_player, 0u);
}

TEST(Rivals, AKillThereCountsForTheKillersFaction) {
  const int field = nanommo::BattleLand();
  nanommo::Content content = *Swords();
  content.factions[1].set_name("Concordia");
  content.factions[2].set_name("Fortuna");
  nanommo::World world(1, nanommo::Terrain(),
                       std::make_shared<const nanommo::Content>(content));
  world.Join(1, {.name = "alice", .faction = 1, .land = field});
  world.Join(
      2, {.name = "bob", .faction = 2, .x = 1.0f, .health = 10, .land = field});
  world.Join(3, {.name = "carol", .faction = 3, .z = 4.0f, .land = field});

  world.Pick(1, 0, 2);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  Wait(world, std::chrono::seconds(1));
  EXPECT_EQ(world.players().at(2).motion, nanommo::Motion::kDead);
  const std::vector<nanommo::BattleKill> kills =
      world.battlefield().TakeKills();
  ASSERT_EQ(kills.size(), 1u);
  EXPECT_EQ(kills[0].killer, 1u);
  EXPECT_EQ(kills[0].victim, 2u);
  EXPECT_EQ(kills[0].faction, 1u);
  EXPECT_TRUE(world.wars().TakeKills().empty());

  std::vector<uint32_t> heard;
  for (const nanommo::Notice& notice : world.TakeNotices()) {
    if (notice.text == "A fighter of Concordia killed a fighter of Fortuna.") {
      EXPECT_EQ(notice.channel, nanommo::protocol::CHANNEL_LAND);
      heard.push_back(notice.player);
    }
  }
  EXPECT_EQ(heard, (std::vector<uint32_t>{1, 2, 3}));
}
