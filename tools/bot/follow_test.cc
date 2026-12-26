#include "tools/bot/follow.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <map>

#include "gtest/gtest.h"

#include "common/terrain/lands.h"
#include "server/world/walking.h"

namespace {
using Clock = std::chrono::steady_clock;

nanommo::protocol::Monster MonsterAt(uint32_t id, float x, float z) {
  nanommo::protocol::Monster monster;
  monster.set_id(id);
  monster.set_drawn_x(x);
  monster.set_drawn_z(z);
  return monster;
}

}  // namespace

TEST(Follow, KeepsItsPlaceRoundThemWhereverTheyGo) {
  const nanommo::Place here = nanommo::FollowPlace(7, 0.0f, 0.0f);
  const nanommo::Place there = nanommo::FollowPlace(7, 10.0f, -4.0f);
  EXPECT_FLOAT_EQ(there.x - here.x, 10.0f);
  EXPECT_FLOAT_EQ(there.z - here.z, -4.0f);
}

TEST(Follow, GivesAHundredFollowersPlacesApart) {
  for (uint32_t one = 1; one <= 100; ++one) {
    const nanommo::Place place = nanommo::FollowPlace(one, 0.0f, 0.0f);
    EXPECT_GE(std::hypot(place.x, place.z), 2.5f);
    EXPECT_LE(std::hypot(place.x, place.z), 15.5f);
    for (uint32_t other = 1; other < one; ++other) {
      const nanommo::Place next = nanommo::FollowPlace(other, 0.0f, 0.0f);
      EXPECT_GE(std::hypot(place.x - next.x, place.z - next.z), 1.5f);
    }
  }
}

nanommo::protocol::Input After(nanommo::KeepingUp& state, int ticks, float x) {
  nanommo::protocol::Input input;
  for (int i = 0; i < ticks; ++i) {
    input = nanommo::KeepUp(state, {.x = x}, 0.0f, 0.0f, false);
  }
  return input;
}

float SpeedOf(const nanommo::protocol::Input& input) {
  return input.x() * (input.run() ? nanommo::kRunSpeed : nanommo::kWalkSpeed);
}

TEST(Follow, SlowsAsItArrivesAndStandsOnceThere) {
  nanommo::KeepingUp state;
  nanommo::protocol::Input input = After(state, 40, 6.0f);
  EXPECT_NEAR(input.x(), 1.0f, 0.01f);
  EXPECT_TRUE(input.run());

  input = After(state, 40, 0.6f);
  EXPECT_GT(input.x(), 0.0f);
  EXPECT_LT(input.x(), 1.0f);
  EXPECT_FALSE(input.run());

  input = After(state, 40, 0.3f);
  EXPECT_EQ(input.x(), 0.0f);
  EXPECT_EQ(input.z(), 0.0f);
  input = nanommo::KeepUp(state, {.x = 1.0f}, 0.0f, 0.0f, false);
  EXPECT_EQ(input.x(), 0.0f);
  input = nanommo::KeepUp(state, {.x = 2.0f}, 0.0f, 0.0f, false);
  EXPECT_GT(input.x(), 0.0f);
}

TEST(Follow, EasesIntoASpeedAndOutOfIt) {
  nanommo::KeepingUp state;
  float before = 0.0f;
  float most = 0.0f;
  float fastest = 0.0f;
  for (int i = 0; i < 80; ++i) {
    const float speed = SpeedOf(After(state, 1, i < 40 ? 6.0f : 0.0f));
    most = std::max(most, std::abs(speed - before));
    fastest = std::max(fastest, speed);
    before = speed;
  }
  EXPECT_NEAR(fastest, nanommo::kRunSpeed, 0.05f);
  EXPECT_LT(most, 0.21f * nanommo::kRunSpeed);
  EXPECT_EQ(before, 0.0f);
}

TEST(Follow, GoesThroughTheGateThatTookThem) {
  for (const nanommo::Gate& gate : nanommo::Gates()) {
    const auto [x, z] = gate.place;
    const bool dungeon = nanommo::Lands()[gate.to].dungeon;
    EXPECT_EQ(nanommo::GateTaken(gate.land, x + 1.0f, z),
              dungeon ? nullptr : &gate);
    EXPECT_EQ(nanommo::GateTaken(gate.land, x + 1.0f, z, true), &gate);
    EXPECT_EQ(nanommo::GateTaken(gate.land, x + 5.0f, z), nullptr);
  }
}

TEST(Follow, KeepsItsSpeedFromAWalkOverToTheKeys) {
  nanommo::KeepingUp state = nanommo::AtARun({.x = 6.0f}, 0.0f, 0.0f);
  EXPECT_NEAR(SpeedOf(After(state, 1, 6.0f)), nanommo::kRunSpeed, 0.01f);
}

TEST(Follow, FightsWhatTheyFightUntilItsOver) {
  nanommo::Assist assist;
  nanommo::protocol::Player them;
  std::map<uint32_t, nanommo::protocol::Monster> monsters{
      {4, MonsterAt(4, 1.0f, 0.0f)}, {5, MonsterAt(5, 3.0f, 0.0f)}};
  const Clock::time_point start = Clock::now();

  EXPECT_EQ(assist.Foe(them, monsters, start), 0u);

  them.set_motion(nanommo::protocol::MOTION_SKILL);
  them.set_target(5);
  EXPECT_EQ(assist.Foe(them, monsters, start), 5u);
  them.set_motion(nanommo::protocol::MOTION_IDLE);

  monsters[5].set_motion(nanommo::protocol::MOTION_DEAD);
  EXPECT_EQ(assist.Foe(them, monsters, start), 0u);
  assist.Hurt(start + std::chrono::seconds(1));
  EXPECT_EQ(assist.Foe(them, monsters, start + std::chrono::seconds(1)), 4u);

  EXPECT_EQ(assist.Foe(them, monsters, start + std::chrono::seconds(10)), 0u);
}
