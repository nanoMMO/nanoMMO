#include "client/scenery/roads.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

#include <gtest/gtest.h>
#include <raylib.h>
#include <raymath.h>

#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

const nanommo::world::World& World() {
  static const nanommo::world::World world =
      *nanommo::ReadWorld(NANOMMO_CONTENT);
  return world;
}

nanommo::Terrain Seen(int land) {
  return nanommo::Terrain(1 + World().lands(land).seed(),
                          nanommo::ShapeOf(World(), land));
}

TEST(Roads, PassThroughTheirPlacesAMeterAtATime) {
  nanommo::world::Road road;
  for (const Vector2 at : {Vector2{0, 0}, Vector2{20, 4}, Vector2{30, 22}}) {
    nanommo::world::Place& through = *road.add_through();
    through.set_x(at.x);
    through.set_z(at.y);
  }
  const std::vector<nanommo::RoadStep> path = nanommo::RoadPath(road);
  float nearest = 100.0f;
  for (std::size_t k = 0; k < path.size(); ++k) {
    nearest = std::min(nearest, Vector2Distance(path[k].at, {20, 4}));
    EXPECT_NEAR(Vector2Length(path[k].way), 1.0f, 1e-4f);
    if (k > 0) {
      EXPECT_LT(Vector2Distance(path[k].at, path[k - 1].at), 1.6f);
    }
  }
  EXPECT_NEAR(nearest, 0.0f, 1e-3f);
  EXPECT_NEAR(Vector2Distance(path.front().at, {0, 0}), 0.0f, 1e-3f);
  EXPECT_NEAR(Vector2Distance(path.back().at, {30, 22}), 0.0f, 1e-3f);
}

TEST(Roads, OfEachLandCanBeWalkedFromEndToEnd) {
  int roads = 0;
  for (int land = 0; land < World().lands_size(); ++land) {
    const nanommo::Terrain terrain = Seen(land);
    const nanommo::world::Land own = nanommo::LandOf(World(), land);
    for (const nanommo::world::Road& road : own.roads()) {
      ++roads;
      const std::vector<nanommo::RoadStep> path = nanommo::RoadPath(road);
      nanommo::Position at{.x = path.front().at.x, .z = path.front().at.y};
      for (const nanommo::RoadStep& step : path) {
        const std::optional<int> storey =
            terrain.Step(at, step.at.x, step.at.y);
        ASSERT_TRUE(storey)
            << own.name() << " at " << step.at.x << " " << step.at.y;
        at = {.x = step.at.x, .z = step.at.y, .storey = *storey};
      }
    }
  }
  EXPECT_GE(roads, 4);
}

TEST(Roads, HaveLanternsOnDryGroundBesideThem) {
  for (int land = 0; land < World().lands_size(); ++land) {
    const nanommo::Terrain terrain = Seen(land);
    const nanommo::world::Land own = nanommo::LandOf(World(), land);
    const std::vector<nanommo::Lantern> lanterns =
        nanommo::RoadLanterns(terrain, own);
    bool lit = false;
    for (const nanommo::world::Road& road : own.roads()) {
      lit = lit || road.lanterns() > 0.0f;
    }
    EXPECT_EQ(!lanterns.empty(), lit) << own.name();
    for (const nanommo::Lantern& lantern : lanterns) {
      EXPECT_TRUE(terrain.GroundFree(lantern.foot.x, lantern.foot.z));
      EXPECT_GT(lantern.foot.y, 0.0f);
      EXPECT_GT(lantern.flame.y, lantern.foot.y + 1.5f);
      for (const nanommo::world::Road& road : own.roads()) {
        for (const nanommo::RoadStep& step : nanommo::RoadPath(road)) {
          EXPECT_GT(Vector2Distance(step.at, {lantern.foot.x, lantern.foot.z}),
                    0.5f * road.width())
              << own.name() << " at " << lantern.foot.x << " "
              << lantern.foot.z;
        }
      }
    }
  }
}

}  // namespace
