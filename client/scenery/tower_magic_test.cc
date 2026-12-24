#include "client/scenery/tower_magic.h"

#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/scenery/knots.h"

namespace {

using nanommo::Knot;
using nanommo::TowerMagic;

constexpr Color kBlue{74, 144, 226, 255};

nanommo::Figure Tower() {
  return {.id = 5,
          .monster = true,
          .color = kBlue,
          .health = 100,
          .max_health = 100,
          .swing = 2.4f,
          .hit = 1.1f,
          .tower = true,
          .position = {3.0f, 1.0f, 4.0f}};
}

nanommo::Figure Throwing(float seconds) {
  nanommo::Figure tower = Tower();
  tower.to = nanommo::protocol::MOTION_ATTACK;
  tower.to_time = seconds;
  tower.aim = Vector3{13.0f, -0.5f, 4.0f};
  return tower;
}

}  // namespace

TEST(TowerMagic, HangsAVortexOverATowerInTheColorOfItsFaction) {
  TowerMagic magic;
  magic.Update({Tower(), nanommo::Figure{.id = 6, .monster = true}}, 0.1f);
  ASSERT_EQ(magic.knots().size(), 1u);
  const Knot& vortex = magic.knots().front();
  EXPECT_EQ(vortex.color.b, kBlue.b);
  EXPECT_FLOAT_EQ(vortex.at.x, 3.0f);
  EXPECT_GT(vortex.at.y, 6.0f);
}

TEST(TowerMagic, ShrinksAwayAsTheTowerFalls) {
  TowerMagic magic;
  nanommo::Figure tower = Tower();
  magic.Update({tower}, 0.1f);
  const float before = magic.knots().front().size;
  tower.to = nanommo::protocol::MOTION_DEAD;
  magic.Update({tower}, 0.25f);
  ASSERT_EQ(magic.knots().size(), 1u);
  EXPECT_LT(magic.knots().front().size, before);
  magic.Update({tower}, 0.5f);
  EXPECT_TRUE(magic.knots().empty());

  TowerMagic late;
  late.Update({tower}, 0.1f);
  EXPECT_TRUE(late.knots().empty());
}

TEST(TowerMagic, ThrowsABallThatLandsOnThePlayerAtTheHit) {
  TowerMagic magic;
  std::vector<Vector3> bursts;
  const auto ball = [&](float seconds) {
    magic.Update({Throwing(seconds)}, 0.05f,
                 [&](Vector3 at, Color) { bursts.push_back(at); });
    return magic.knots().size() == 2 ? magic.knots().back().at
                                     : Vector3{0.0f, -100.0f, 0.0f};
  };
  EXPECT_FLOAT_EQ(ball(0.3f).x, 3.0f);
  const float half = ball(0.8f).x;
  EXPECT_GT(half, 4.0f);
  EXPECT_LT(half, 12.0f);
  EXPECT_GT(ball(1.0f).x, half);
  EXPECT_TRUE(bursts.empty());

  EXPECT_FLOAT_EQ(ball(1.12f).x, 13.0f);
  ASSERT_EQ(bursts.size(), 1u);
  EXPECT_FLOAT_EQ(bursts.front().x, 13.0f);
  EXPECT_NEAR(bursts.front().y, 1.6f, 0.01f);
  ball(1.2f);
  EXPECT_EQ(bursts.size(), 1u);
  EXPECT_FLOAT_EQ(ball(2.0f).y, -100.0f);

  EXPECT_FLOAT_EQ(ball(2.7f).x, 3.0f);
  ball(3.55f);
  EXPECT_EQ(bursts.size(), 2u);
}
