#include "client/scenery/waymarks.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <gtest/gtest.h>
#include <raylib.h>

#include "common/content/content.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

TEST(Waymarks, StandWhereAQuestPromisesAMark) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  int marks = 0;
  for (const auto& [id, quest] : content.quests) {
    for (const nanommo::quests::Visit& visit : quest.visit()) {
      if (!visit.where().starts_with("The mark")) {
        continue;
      }
      ++marks;
      const int land = nanommo::LandNamed(visit.land());
      const nanommo::world::Land own = nanommo::LandOf(content.world, land);
      const nanommo::Terrain terrain(1 + own.seed(),
                                     nanommo::ShapeOf(content.world, land));
      float nearest = 100.0f;
      for (const nanommo::world::Waymark& waymark : own.waymarks()) {
        nearest = std::min(nearest, std::hypot(waymark.x() - visit.x(),
                                               waymark.z() - visit.z()));
        EXPECT_FALSE(terrain.Walkable(waymark.x(), waymark.z()));
      }
      EXPECT_LT(nearest, 4.0f) << visit.where();
      EXPECT_TRUE(terrain.Walkable(visit.x(), visit.z())) << visit.where();
    }
  }
  EXPECT_EQ(marks, 2);
}

TEST(Waymarks, StandOnTheGroundAndRiseOverAPlayer) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::world::Land own = nanommo::LandOf(world, 1);
  const nanommo::Terrain terrain(1 + own.seed(), nanommo::ShapeOf(world, 1));
  ASSERT_FALSE(own.waymarks().empty());
  for (const nanommo::world::Waymark& waymark : own.waymarks()) {
    const std::vector<nanommo::Face> faces =
        nanommo::BuildWaymark(terrain, own.stones(), waymark);
    EXPECT_LT(faces.size(), 1500u);
    const float ground = terrain.Height(waymark.x(), waymark.z());
    float low = 100.0f;
    float high = 0.0f;
    for (const nanommo::Face& face : faces) {
      for (const Vector3 corner : {face.a, face.b, face.c}) {
        low = std::min(low, corner.y - ground);
        high = std::max(high, corner.y - ground);
        EXPECT_LT(std::hypot(corner.x - waymark.x(), corner.z - waymark.z()),
                  1.1f);
      }
    }
    EXPECT_LT(low, -0.05f);
    EXPECT_GT(high, 1.9f);
  }
}

}  // namespace
