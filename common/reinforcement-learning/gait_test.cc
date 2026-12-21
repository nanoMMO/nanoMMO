#include "common/reinforcement-learning/gait.h"

#include <array>

#include "gtest/gtest.h"

namespace nanommo {
namespace {
TEST(GaitTest, TheTwoHalvesTrade) {
  const std::array<double, 8> first = PlannedHeights(0.225, true);
  const std::array<double, 8> second = PlannedHeights(0.725, true);
  for (int i : kGaitFirst) {
    EXPECT_DOUBLE_EQ(first[i], kGaitSwingHeight);
    EXPECT_EQ(second[i], 0);
    EXPECT_FALSE(PlannedDown(0.225, true)[i]);
    EXPECT_TRUE(PlannedDown(0.725, true)[i]);
  }
  for (int i : kGaitSecond) {
    EXPECT_EQ(first[i], 0);
    EXPECT_DOUBLE_EQ(second[i], kGaitSwingHeight);
  }
}

TEST(GaitTest, AllDownBetweenTheHalvesAndStandingStill) {
  for (bool down : PlannedDown(0.47, true)) EXPECT_TRUE(down);
  for (bool down : PlannedDown(0.225, false)) EXPECT_TRUE(down);
  EXPECT_FALSE(Moving({}));
  EXPECT_TRUE(Moving({.forward = 0.4}));
  EXPECT_TRUE(Moving({.turn = 0.8}));
}

}  // namespace
}  // namespace nanommo
