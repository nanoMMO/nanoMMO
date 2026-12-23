#include "client/scenery/footbridge.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include <gtest/gtest.h>
#include <raylib.h>
#include <raymath.h>

#include "client/scenery/shapes.h"
#include "common/content/roads.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

struct Seen {
  Seen()
      : world(*nanommo::ReadWorld(NANOMMO_CONTENT)),
        own(nanommo::LandOf(world, nanommo::LandNamed("Meadows"))),
        terrain(1 + own.seed(),
                nanommo::ShapeOf(world, nanommo::LandNamed("Meadows"))),
        built(nanommo::BuildFootbridges(terrain, own)) {}

  nanommo::world::World world;
  nanommo::world::Land own;
  nanommo::Terrain terrain;
  std::vector<nanommo::Footbridge> built;
};

TEST(Footbridges, HaveTheirPlanksUnderAWalkersFeet) {
  const Seen seen;
  ASSERT_FALSE(seen.built.empty());
  for (std::size_t k = 0; k < seen.built.size(); ++k) {
    const nanommo::Bridge& bridge = seen.terrain.bridges()[k];
    int gaps = 0;
    int looked = 0;
    for (float along = 0.3f; along < bridge.length() - 0.3f; along += 0.11f) {
      const auto [x, z] = bridge.At(along, 0.2f);
      const float top = nanommo::HighestOver(seen.built[k].parts.solid, x, z,
                                             bridge.Height(along) - 1.0f);
      ++looked;
      if (std::abs(top - bridge.Height(along)) > 0.05f) {
        ++gaps;
      }
    }
    EXPECT_LT(gaps, looked / 4);
  }
}

TEST(Footbridges, StandInTheRiverBed) {
  const Seen seen;
  for (std::size_t k = 0; k < seen.built.size(); ++k) {
    float lowest = 10.0f;
    for (const nanommo::Face& face : seen.built[k].parts.solid) {
      lowest = std::min({lowest, face.a.y, face.b.y, face.c.y});
    }
    EXPECT_LT(lowest, -0.5f);
  }
}

TEST(Footbridges, CarryALanternAtEachEnd) {
  const Seen seen;
  const auto lanterns = nanommo::BridgeLanterns(seen.terrain, seen.own);
  const auto lit = std::ranges::count_if(
      nanommo::BridgesOf(seen.own), [&](const nanommo::RoadBridge& bridge) {
        return seen.own.roads(bridge.road).bridge().lanterns();
      });
  EXPECT_EQ(lanterns.size(), static_cast<std::size_t>(2 * lit));
  for (const nanommo::Lantern& lantern : lanterns) {
    EXPECT_GT(lantern.flame.y - lantern.foot.y, 1.9f);
  }
}

}  // namespace
