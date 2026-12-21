#include "common/reinforcement-learning/body.h"

#include <array>

#include "gtest/gtest.h"

namespace nanommo {
namespace {
TEST(SpiderBodyTest, StandsOnItsEightFeet) {
  SpiderBody spider;
  spider.Reset(0, 0, 0, 0.5);
  const std::array<float, kSpiderJoints> still{};
  for (int t = 0; t < 100; t++) spider.Step(still);
  EXPECT_GT(spider.data().qpos[2], 0.08);
  EXPECT_LT(spider.Sense().down[2], -0.99);
  for (bool down : spider.FeetDown()) EXPECT_TRUE(down);
}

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
