#include "client/figures/footing.h"

#include <cmath>
#include <cstdint>
#include <memory>
#include <numbers>

#include "gtest/gtest.h"

#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace nanommo {
namespace {

constexpr float kFrame = 1.0f / 60.0f;

// A stair that turns twice round the middle, a storey each time.
Terrain Winding() {
  StoreyPlan plan;
  for (int storey = 1; storey <= 2; ++storey) {
    const float high = 5.0f * static_cast<float>(storey);
    plan.floors.push_back({.storey = storey,
                           .round = true,
                           .middle_x = 40.0f,
                           .inner = 1.0f,
                           .outer = 4.0f,
                           .from = 0.0f,
                           .sweep = 1.0f,
                           .low = high - 5.0f,
                           .high = high,
                           .rise = Floor::Rise::kTurn});
  }
  IslandShape shape;
  shape.storeys = std::make_shared<Storeys>(plan);
  return {1, shape};
}

TEST(Footing, ClimbsAStairWithoutAJumpWhereTheStoreyChanges) {
  const Terrain stair = Winding();
  Footing footing;
  float before = NAN;
  for (int degree = 10; degree < 700; ++degree) {
    const float turn = static_cast<float>(degree) / 360.0f;
    const float angle = 2.0f * std::numbers::pi_v<float> * turn;
    // The storey comes a few degrees early or late, as it's another place's.
    const int storey = degree % 7 < 3 ? static_cast<int>(turn + 0.03f) + 1
                                      : static_cast<int>(turn - 0.03f) + 1;
    const float height =
        footing.HeightOf(1, 40.0f + 2.5f * std::cos(angle),
                         2.5f * std::sin(angle), storey, stair, kFrame);
    if (!std::isnan(before)) {
      ASSERT_LT(std::abs(height - before), 0.1f) << degree;
    }
    before = height;
  }
  EXPECT_NEAR(before, 5.0f * 699.0f / 360.0f, 0.1f);
}

TEST(Footing, BelievesTheServerAboutAStoreyThatLasts) {
  const Terrain stair = Winding();
  Footing footing;
  const float low = footing.HeightOf(1, 40.0f, 2.5f, 1, stair, kFrame);
  EXPECT_FLOAT_EQ(footing.HeightOf(1, 40.0f, 2.5f, 2, stair, kFrame), low);
  float height = low;
  for (float waited = 0.0f; waited < 0.5f; waited += kFrame) {
    height = footing.HeightOf(1, 40.0f, 2.5f, 2, stair, kFrame);
  }
  EXPECT_NEAR(height, low + 5.0f, 0.01f);
}

}  // namespace
}  // namespace nanommo
