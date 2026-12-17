#include "common/reinforcement-learning/body.h"

#include <array>

#include "gtest/gtest.h"

namespace nanommo {
namespace {

// With each joint held in the middle, the spider drops onto its feet and
// stands there, level, on all eight.
TEST(SpiderBodyTest, StandsOnItsEightFeet) {
  SpiderBody spider;
  spider.Reset(0, 0, 0, 0.5);
  const std::array<float, kSpiderJoints> still{};
  for (int t = 0; t < 100; t++) spider.Step(still);
  EXPECT_GT(spider.data().qpos[2], 0.08);
  EXPECT_LT(spider.Sense().down[2], -0.99);
  for (bool down : spider.FeetDown()) EXPECT_TRUE(down);
}

// Asked to lift every femur, it lets its body down onto the ground, which
// the touch sensors see as no foot pressing on it.
TEST(SpiderBodyTest, FeetLeaveTheGroundWhenTheLegsLift) {
  SpiderBody spider;
  spider.Reset(0, 0, 0, 0);
  std::array<float, kSpiderJoints> lift{};
  for (int i = 1; i < kSpiderJoints; i += 3) lift[i] = 1;
  for (int t = 0; t < 100; t++) spider.Step(lift);
  int down = 0;
  for (bool foot : spider.FeetDown()) down += foot;
  EXPECT_LT(down, 8);
}

}  // namespace
}  // namespace nanommo
