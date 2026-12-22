#include "client/ui/looks/castle_print.h"

#include <cstddef>
#include <optional>

#include <raylib.h>
#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::looks::LevelAt;

class CastlePrint : public testing::Test {
 protected:
  void SetUp() override {
    const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
    for (int land = 0; land < world.lands_size(); ++land) {
      if (world.lands(land).has_castle()) {
        castle_ = world.lands(land).castle();
        terrain_.emplace(1 + world.lands(land).seed(),
                         nanommo::ShapeOf(world, land));
      }
    }
    ASSERT_TRUE(terrain_);
    courts_ = terrain_->Height(castle_.x(), castle_.z());
  }

  std::optional<float> Level(float x, float z, float over) const {
    return LevelAt(*terrain_,
                   {castle_.x() + x, courts_ + over, castle_.z() + z});
  }

  nanommo::castle::Castle castle_;
  std::optional<nanommo::Terrain> terrain_;
  float courts_ = 0.0f;
};

TEST_F(CastlePrint, ShowsTheRoofsToThoseInTheOpen) {
  EXPECT_FALSE(Level(0.0f, 10.0f, 0.0f));
  EXPECT_FALSE(Level(0.0f, 80.0f, -2.0f));
  EXPECT_FALSE(Level(0.0f, 120.0f, -10.0f));
  EXPECT_FALSE(Level(-30.0f, 46.0f, castle_.storey()));
  EXPECT_FALSE(LevelAt(nanommo::Terrain(), {0.0f, 0.0f, 0.0f}));
}

TEST_F(CastlePrint, ShowsTheStoreyUnderTheFeetOfThoseInside) {
  const float storey = castle_.storey();
  const nanommo::castle::Rect& west = castle_.wings(1).in();
  const float x = (west.x0() + west.x1()) / 2.0f;
  for (const int floor : {-1, 0, 1, 2, 3}) {
    const float over = static_cast<float>(floor) * storey;
    const std::optional<float> level = Level(x, 0.0f, over);
    ASSERT_TRUE(level) << floor;
    EXPECT_NEAR(*level, courts_ + over, 0.05f) << floor;
    EXPECT_NEAR(Level(x, 0.0f, over + 0.4f * storey).value_or(0.0f),
                courts_ + over, 0.05f)
        << floor;
  }
}

}  // namespace
