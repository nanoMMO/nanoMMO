#include "tools/bot/follow.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <map>

#include "gtest/gtest.h"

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
  const float ring = std::hypot(here.x, here.z);
  EXPECT_GE(ring, 2.5f - 1e-4f);
  EXPECT_LE(ring, 5.0f + 1e-4f);
}

TEST(Follow, SlowsAsItArrivesAndStandsOnceThere) {
  nanommo::KeepingUp state;
  // Far off, at a run, flat out.
  nanommo::protocol::Input input =
      nanommo::KeepUp(state, {.x = 6.0f}, 0.0f, 0.0f, false);
  EXPECT_FLOAT_EQ(input.x(), 1.0f);
  EXPECT_TRUE(input.run());

  // Near, slower, and walking once under a metre and a half.
  input = nanommo::KeepUp(state, {.x = 0.6f}, 0.0f, 0.0f, false);
  EXPECT_GT(input.x(), 0.0f);
  EXPECT_LT(input.x(), 1.0f);
  EXPECT_FALSE(input.run());

  // There, it stands, and a step off its place doesn't set it going again.
  input = nanommo::KeepUp(state, {.x = 0.3f}, 0.0f, 0.0f, false);
  EXPECT_EQ(input.x(), 0.0f);
  EXPECT_EQ(input.z(), 0.0f);
  input = nanommo::KeepUp(state, {.x = 1.0f}, 0.0f, 0.0f, false);
  EXPECT_EQ(input.x(), 0.0f);
  input = nanommo::KeepUp(state, {.x = 2.0f}, 0.0f, 0.0f, false);
  EXPECT_GT(input.x(), 0.0f);
}

TEST(Follow, FightsWhatTheyFightUntilItsOver) {
  nanommo::Assist assist;
  nanommo::protocol::Player them;
  std::map<uint32_t, nanommo::protocol::Monster> monsters{
      {4, MonsterAt(4, 1.0f, 0.0f)}, {5, MonsterAt(5, 3.0f, 0.0f)}};
  const Clock::time_point start = Clock::now();

  // Before a swing, a hit or a blow, there's no fight.
  EXPECT_EQ(assist.Foe(them, monsters, start), 0u);

  // A swing at the farther one makes it theirs.
  them.set_motion(nanommo::protocol::MOTION_SKILL);
  them.set_target(5);
  EXPECT_EQ(assist.Foe(them, monsters, start), 5u);
  them.set_motion(nanommo::protocol::MOTION_IDLE);

  // Dead, it's over, and a blow on them makes the nearest theirs.
  monsters[5].set_motion(nanommo::protocol::MOTION_DEAD);
  EXPECT_EQ(assist.Foe(them, monsters, start), 0u);
  assist.Hurt(start + std::chrono::seconds(1));
  EXPECT_EQ(assist.Foe(them, monsters, start + std::chrono::seconds(1)), 4u);

  // Eight seconds without a swing, a hit or a blow, they've stopped.
  EXPECT_EQ(assist.Foe(them, monsters, start + std::chrono::seconds(10)), 0u);
}
