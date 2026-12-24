#include "client/render/rock_cut.h"

#include <raylib.h>
#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

class RockCutTest : public testing::Test {
 protected:
  RockCutTest() {
    while (terrain_.FromCanyons(wall_, z_) < 0.0f) {
      wall_ += 0.1f;
    }
  }

  const nanommo::world::World world_ = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const int battle_ = nanommo::BattleLandOf(world_);
  const nanommo::Terrain terrain_{1 + nanommo::LandOf(world_, battle_).seed(),
                                  nanommo::ShapeOf(world_, battle_)};
  const float z_ = -74.0f;
  float wall_ = 0.0f;
};

TEST_F(RockCutTest, TakesTheRockBetweenTheCameraAndThePlayer) {
  const nanommo::RockCut cut(terrain_, {wall_ + 5.0f, 4.0f, z_},
                             {wall_ - 1.0f, 1.0f, z_});
  ASSERT_TRUE(cut.cuts());
  EXPECT_LT(cut.Left(wall_ + 1.0f, z_), 0.01f);
  EXPECT_LT(cut.Left(wall_ + 1.0f, z_ + 4.0f), 0.01f);
  float across = 0.0f;
  while (terrain_.FromCanyons(across, z_) < 1.0f) {
    across -= 0.1f;
  }
  EXPECT_EQ(cut.Left(across, z_), 1.0f);
}

TEST_F(RockCutTest, LeavesTheRockPastThePlayer) {
  const nanommo::RockCut cut(terrain_, {wall_ + 3.0f, 4.0f, z_ - 5.0f},
                             {wall_ - 1.0f, 1.0f, z_});
  ASSERT_TRUE(cut.cuts());
  EXPECT_LT(cut.Left(wall_ + 1.0f, z_ - 4.0f), 0.01f);
  EXPECT_EQ(cut.Left(wall_ + 1.0f, z_ + 6.0f), 1.0f);
}

TEST_F(RockCutTest, LeavesAllOfItToACameraInTheOpen) {
  const nanommo::RockCut cut(terrain_, {0.0f, 4.0f, z_ - 8.0f},
                             {0.0f, 1.0f, z_});
  EXPECT_FALSE(cut.cuts());
  EXPECT_EQ(cut.Left(wall_ + 1.0f, z_ - 6.0f), 1.0f);
}

}  // namespace
