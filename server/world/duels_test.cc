#include "server/world/duels.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <set>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/skills.h"
#include "common/content/world.h"
#include "common/terrain/terrain.h"
#include "server/testing/test_content.h"
#include "server/world/world.h"

namespace {
constexpr std::chrono::milliseconds kTick(50);

nanommo::World Island() {
  return nanommo::World(
      1,
      nanommo::Terrain(
          1, nanommo::PlainShape(*nanommo::ReadWorld(NANOMMO_CONTENT))),
      nanommo::testing::With(nanommo::testing::Sword()));
}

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

void StartDuel(nanommo::World& world) {
  ASSERT_TRUE(world.dueling().Ask(1, "bob").ok());
  ASSERT_TRUE(world.dueling().Answer(2, true).ok());
  Wait(world, nanommo::Duels::kCountdown);
  ASSERT_EQ(world.dueling().Of(1).state(), nanommo::protocol::DUEL_FIGHTING);
  world.TakeNotices();
}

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

TEST(Duels, AChallengeWaitsForAYes) {
  nanommo::World world = Island();
  world.Join(1, {.name = "alice", .x = -2.0f});
  world.Join(2, {.name = "bob", .x = 3.0f});

  ASSERT_TRUE(world.dueling().Ask(1, "BOB").ok());
  const std::vector<nanommo::Notice> notices = world.TakeNotices();
  ASSERT_EQ(notices.size(), 2u);
  EXPECT_EQ(notices[0].player, 2u);
  EXPECT_EQ(notices[0].text,
            "alice asks you to duel. Type /duel yes to say yes.");
  EXPECT_EQ(notices[1].text, "You asked bob to duel.");
  EXPECT_EQ(world.dueling().Of(1).state(), nanommo::protocol::DUEL_ASKING);
  EXPECT_EQ(world.dueling().Of(2).state(), nanommo::protocol::DUEL_ASKED);
  EXPECT_EQ(world.dueling().Of(2).opponent(), "alice");
  EXPECT_EQ(world.dueling().TakeNews(), (std::set<uint32_t>{1, 2}));

  Wait(world, std::chrono::seconds(10));
  EXPECT_EQ(world.dueling().Of(2).state(), nanommo::protocol::DUEL_ASKED);
  EXPECT_EQ(world.dueling().Answer(1, true).message(),
            "Nobody's asked you to duel.");
  ASSERT_TRUE(world.dueling().Answer(2, true).ok());

  nanommo::protocol::Duel duel = world.dueling().Of(2);
  EXPECT_EQ(duel.state(), nanommo::protocol::DUEL_COUNTDOWN);
  EXPECT_EQ(duel.countdown(), 3000u);
  EXPECT_EQ(duel.flag().x_cm(), -200);
  EXPECT_EQ(world.dueling().TakeNews(), (std::set<uint32_t>{1, 2}));

  Wait(world, std::chrono::seconds(1));
  EXPECT_EQ(world.dueling().Of(1).countdown(), 2000u);
  EXPECT_EQ(world.dueling().TakeNews(), (std::set<uint32_t>{1, 2}));
  Wait(world, std::chrono::milliseconds(1950));
  EXPECT_EQ(world.dueling().Of(1).state(), nanommo::protocol::DUEL_COUNTDOWN);
  world.Step(kTick);
  duel = world.dueling().Of(1);
  EXPECT_EQ(duel.state(), nanommo::protocol::DUEL_FIGHTING);
  EXPECT_EQ(duel.opponent_id(), 2u);
}

TEST(Duels, TooFarToChallenge) {
  nanommo::World world = Island();
  world.Join(1, {.name = "alice"});
  world.Join(2, {.name = "bob", .x = 10.5f});
  EXPECT_EQ(world.dueling().Ask(1, "bob").message(),
            "You're too far away to duel bob.");
  EXPECT_EQ(world.dueling().Of(2).state(), nanommo::protocol::DUEL_NONE);
  EXPECT_TRUE(world.TakeNotices().empty());
}

TEST(Duels, NearEnoughToChallenge) {
  nanommo::World world = Island();
  world.Join(1, {.name = "alice"});
  world.Join(2, {.name = "bob", .x = 10.0f});
  ASSERT_TRUE(world.dueling().Ask(1, "bob").ok());
  EXPECT_EQ(world.dueling().Of(2).state(), nanommo::protocol::DUEL_ASKED);
}

TEST(Duels, AnAskRunsOutAfterThirtySeconds) {
  nanommo::World world = Island();
  world.Join(1, {.name = "alice"});
  world.Join(2, {.name = "bob", .x = 3.0f});
  ASSERT_TRUE(world.dueling().Ask(1, "bob").ok());
  world.TakeNotices();
  world.dueling().TakeNews();

  Wait(world, std::chrono::milliseconds(29950));
  EXPECT_EQ(world.dueling().Of(2).state(), nanommo::protocol::DUEL_ASKED);
  world.Step(kTick);
  EXPECT_EQ(world.dueling().Of(1).state(), nanommo::protocol::DUEL_NONE);
  EXPECT_EQ(world.dueling().Of(2).state(), nanommo::protocol::DUEL_NONE);
  EXPECT_EQ(world.dueling().TakeNews(), (std::set<uint32_t>{1, 2}));
  const std::vector<nanommo::Notice> notices = world.TakeNotices();
  ASSERT_EQ(notices.size(), 1u);
  EXPECT_EQ(notices[0].player, 1u);
  EXPECT_EQ(notices[0].text, "bob didn't answer, so there's no duel.");
  EXPECT_EQ(world.dueling().Answer(2, true).message(),
            "Nobody's asked you to duel.");
}

TEST(Duels, LeavingTheFlagLosesTheDuel) {
  nanommo::World world = Island();
  world.Join(1, {.name = "alice"});
  world.Join(2, {.name = "bob", .x = 3.0f});
  ASSERT_TRUE(world.dueling().Ask(1, "bob").ok());
  ASSERT_TRUE(world.dueling().Answer(2, true).ok());
  Wait(world, nanommo::Duels::kCountdown);
  ASSERT_EQ(world.dueling().Of(2).state(), nanommo::protocol::DUEL_FIGHTING);
  world.TakeNotices();

  const nanommo::Place away{.x = 40.0f, .z = 0.0f};
  ASSERT_TRUE(world.terrain().Walkable(away.x, away.z));
  world.WalkTo(2, nanommo::PositionOf(away));
  const auto from_flag = [&world] {
    const nanommo::Player& bob = world.players().at(2);
    return std::hypot(bob.x.metres(), bob.z.metres());
  };
  for (int tick = 0; from_flag() <= nanommo::Duels::kFlagReach; ++tick) {
    ASSERT_EQ(world.dueling().Of(2).state(), nanommo::protocol::DUEL_FIGHTING);
    ASSERT_LT(tick, 400) << "bob didn't get far enough";
    world.Step(kTick);
  }
  EXPECT_EQ(world.dueling().Of(1).state(), nanommo::protocol::DUEL_NONE);
  const std::vector<nanommo::Notice> notices = world.TakeNotices();
  ASSERT_EQ(notices.size(), 3u);
  EXPECT_EQ(notices[0].player, 2u);
  EXPECT_EQ(notices[0].text, "You went too far from the flag.");
  EXPECT_EQ(notices[1].text, "alice won the duel.");
  EXPECT_EQ(notices[2].player, 1u);
  EXPECT_EQ(notices[2].text, "You won the duel against bob.");
}

TEST(Duels, DuelistsHitEachOther) {
  nanommo::World world(1, nanommo::Terrain(), Swords());
  world.Join(1, {.name = "alice"});
  world.Join(2, {.name = "bob", .x = 1.0f});
  StartDuel(world);

  world.Pick(1, 0, 2);
  world.Pick(2, 0, 1);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  world.SetInput(2, 0.0f, 0.0f, false, true);
  world.TakeEvents();
  Wait(world, std::chrono::seconds(1));
  EXPECT_EQ(world.players().at(1).health, 100 - 15);
  EXPECT_EQ(world.players().at(2).health, 100 - 15);
  int hurt = 0;
  for (const nanommo::Event& event : world.TakeEvents()) {
    if (event.kind == nanommo::Event::Kind::kHurt) {
      EXPECT_EQ(event.amount, 15u);
      ++hurt;
    }
  }
  EXPECT_EQ(hurt, 2);
  EXPECT_EQ(world.dueling().Of(1).state(), nanommo::protocol::DUEL_FIGHTING);
}

TEST(Duels, OthersCantHitADuelist) {
  nanommo::World world(1, nanommo::Terrain(), Swords());
  world.Join(1, {.name = "alice", .skills = {1}});
  world.Join(2, {.name = "bob", .x = 1.0f});
  world.Join(3, {.name = "carol", .x = -1.0f, .skills = {1}});
  StartDuel(world);

  world.Pick(3, 0, 1);
  world.Pick(1, 0, 3);
  EXPECT_EQ(world.players().at(3).target_player, 0u);
  EXPECT_EQ(world.players().at(1).target_player, 0u);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  world.SetInput(3, 0.0f, 0.0f, false, true);
  Wait(world, std::chrono::seconds(1));
  EXPECT_EQ(world.players().at(1).health, 100);
  EXPECT_EQ(world.players().at(2).health, 100);
  EXPECT_EQ(world.players().at(3).health, 100);

  world.SetInput(1, 0.0f, 0.0f, false);
  world.SetInput(3, 0.0f, 0.0f, false);
  Wait(world, std::chrono::seconds(2));
  world.UseSkill(1, 1);
  world.UseSkill(3, 1);
  Wait(world, std::chrono::seconds(1));
  EXPECT_EQ(world.players().at(2).health, 100 - 25);
  EXPECT_EQ(world.players().at(1).health, 100);
  EXPECT_EQ(world.players().at(3).health, 100);
}

TEST(Duels, ADuelEndsAtOneHealthAndNobodyDies) {
  nanommo::World world(1, nanommo::Terrain(), Swords());
  world.Join(1, {.name = "alice"});
  world.Join(2, {.name = "bob", .x = 1.0f, .health = 10});
  StartDuel(world);

  world.Pick(1, 0, 2);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  Wait(world, std::chrono::seconds(1));
  const nanommo::Player& bob = world.players().at(2);
  EXPECT_EQ(bob.health, 1);
  EXPECT_NE(bob.motion, nanommo::Motion::kDead);
  EXPECT_EQ(world.dueling().Of(2).state(), nanommo::protocol::DUEL_NONE);
  const std::vector<nanommo::Notice> notices = world.TakeNotices();
  ASSERT_EQ(notices.size(), 2u);
  EXPECT_EQ(notices[0].player, 2u);
  EXPECT_EQ(notices[0].text, "alice won the duel.");
  EXPECT_EQ(notices[1].player, 1u);
  EXPECT_EQ(notices[1].text, "You won the duel against bob.");

  EXPECT_EQ(world.players().at(1).target_player, 0u);
  Wait(world, std::chrono::seconds(4));
  EXPECT_EQ(bob.health, 1);
}

TEST(Duels, ASwingAtWhereTheyWereMissesWithoutCompensation) {
  nanommo::World world(1, nanommo::Terrain(), Swords());
  world.Join(1, {.name = "alice"});
  world.Join(2, {.name = "bob", .x = 1.0f});
  StartDuel(world);

  SwingAsBobRunsOff(world);
  EXPECT_EQ(world.players().at(2).health, 100);
}

TEST(Duels, AHitOnWhereTheyWereLands) {
  nanommo::World world(1, nanommo::Terrain(), Swords());
  world.Join(1, {.name = "alice"});
  world.Join(2, {.name = "bob", .x = 1.0f});
  StartDuel(world);

  world.SetBehind(1, std::chrono::milliseconds(150));
  SwingAsBobRunsOff(world);
  EXPECT_EQ(world.players().at(2).health, 100 - 15);
  EXPECT_GT(world.players().at(2).x, 1.6f);
}
