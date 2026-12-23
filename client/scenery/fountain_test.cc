#include "client/scenery/fountain.h"

#include <cstddef>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "client/scenery/buildings.h"
#include "common/content/buildings.h"

namespace {

nanommo::Placed Fountain() {
  nanommo::world::Building building;
  building.mutable_fountain();
  return {.building = nanommo::Filled(building),
          .frame = {.origin = {3.0f, 1.0f, -2.0f}},
          .foot = 1.0f};
}

}  // namespace

TEST(Fountain, SheetsLandOnTheWaterBelow) {
  const nanommo::FountainWater water = nanommo::WaterOf({Fountain()});
  ASSERT_GT(water.spills.size(), 1u);
  ASSERT_EQ(water.pools.size(), water.spills.size() + 1);
  for (std::size_t k = 0; k < water.spills.size(); ++k) {
    const nanommo::Spill& spill = water.spills[k];
    EXPECT_NEAR(spill.at.y - spill.drop, water.pools[k].at.y, 1e-5f);
    EXPECT_GT(water.pools[k].lands, spill.radius);
    EXPECT_LT(water.pools[k].lands, water.pools[k].radius);
    EXPECT_LT(water.pools[k].at.y, water.pools[k + 1].at.y);
  }
}

TEST(Fountain, StaysWithinItsFootprint) {
  const nanommo::Placed placed = Fountain();
  const float radius = placed.building.fountain().radius();
  const nanommo::BuiltParts parts = nanommo::BuildFountain(placed, 0.5f);
  ASSERT_FALSE(parts.solid.empty());
  for (const nanommo::Face& face : parts.solid) {
    for (const Vector3& at : {face.a, face.b, face.c}) {
      EXPECT_LT(Vector2Length({at.x - 3.0f, at.z + 2.0f}), radius + 0.05f);
    }
  }
}
