#include "client/scenery/paving.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/scenery/lamplight.h"
#include "client/scenery/meadow.h"
#include "client/scenery/roads.h"
#include "client/scenery/survey.h"
#include "client/scenery/undergrowth.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

nanommo::world::Paving Crossroads() {
  nanommo::world::Paving paving;
  paving.set_cobble(0.4f);
  nanommo::world::Square& square = *paving.add_squares();
  square.set_across(8.0f);
  nanommo::world::Lane& lane = *paving.add_lanes();
  lane.set_width(2.0f);
  lane.add_route()->set_x(4.0f);
  lane.add_route()->set_x(20.0f);
  return paving;
}

}  // namespace

TEST(Paving, KnowsHowFarInsideAPlaceIs) {
  const nanommo::Paved paved(Crossroads());
  EXPECT_NEAR(paved.Inside(0.0f, 0.0f), 4.0f, 0.01f);
  EXPECT_NEAR(paved.Inside(0.0f, 5.0f), -1.0f, 0.01f);
  EXPECT_NEAR(paved.Inside(12.0f, 0.5f), 0.5f, 0.05f);
  EXPECT_NEAR(paved.Inside(12.0f, 3.0f), -2.0f, 0.05f);
  EXPECT_LT(nanommo::Paved(nanommo::world::Paving()).Inside(0.0f, 0.0f), 0.0f);
}

TEST(Paving, ThinsOutWhereALaneEndsInTheOpen) {
  const nanommo::Paved paved(Crossroads());
  constexpr float kEnd = 20.0f;
  const float last = kEnd + nanommo::Paved::kFrays;
  EXPECT_EQ(paved.Frayed(kEnd - 1.0f, 0.0f), 0.0f);
  EXPECT_NEAR(paved.Frayed(kEnd + nanommo::Paved::kFrays / 2.0f, 0.0f), 0.5f,
              0.05f);
  EXPECT_NEAR(paved.Frayed(last, 0.0f), 1.0f, 0.01f);
  EXPECT_GT(paved.Inside(last - 0.5f, 0.0f), 0.0f);
  EXPECT_LT(paved.Inside(last - 0.5f, 0.0f), paved.Inside(kEnd, 0.0f));
  EXPECT_LT(paved.Inside(last + 1.0f, 0.0f), 0.0f);
}

TEST(Paving, StaysWholeWhereALaneMeetsASquare) {
  const nanommo::Paved paved(Crossroads());
  EXPECT_EQ(paved.Frayed(4.0f, 0.0f), 0.0f);
  EXPECT_LT(paved.Inside(-5.0f, 0.0f), 0.0f);
}

TEST(Paving, CobblesLieOnThePavingAsHighAsPlayersWalk) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(world, 0));
  const nanommo::world::Paving paving =
      nanommo::LandOf(world, 0).town().paving();
  const nanommo::Paved paved(paving);
  int cobbles = 0;
  for (const nanommo::Raised& patch :
       nanommo::LayCobbles(terrain, paving, paved, 0.6f)) {
    for (const nanommo::Face& face : patch.parts.fine) {
      ++cobbles;
      for (const Vector3& at : {face.a, face.b, face.c}) {
        ASSERT_GT(paved.Inside(at.x, at.z), -0.75f) << at.x << ", " << at.z;
        ASSERT_NEAR(at.y, terrain.Height(at.x, at.z), 0.16f)
            << at.x << ", " << at.z;
      }
    }
  }
  EXPECT_GT(cobbles, 10000);
}

TEST(Paving, NoPlantGrowsOnItOrInsideAHouse) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::world::Land own = nanommo::LandOf(world, 0);
  const nanommo::Paved paved(own.town().paving());
  for (const uint32_t seed : {1u, 2u, 7u, 90u}) {
    const nanommo::Terrain terrain(seed, nanommo::ShapeOf(world, 0));
    const nanommo::Survey survey(terrain, own, 0);
    const std::vector<nanommo::Planted> planted =
        nanommo::PlacePlants(terrain, survey, nanommo::BiomeOf(0).plants());
    EXPECT_GT(planted.size(), 1000u);
    for (const nanommo::Planted& plant : planted) {
      EXPECT_LT(paved.Inside(plant.at.x, plant.at.z), 0.0f)
          << plant.at.x << ", " << plant.at.z << " of seed " << seed;
      for (const nanommo::Footprint& house : terrain.footprints()) {
        const float dx = plant.at.x - house.x;
        const float dz = plant.at.z - house.z;
        const float across =
            std::abs(dx * std::cos(house.yaw) + dz * std::sin(house.yaw));
        const float ahead =
            std::abs(dx * std::sin(house.yaw) - dz * std::cos(house.yaw));
        EXPECT_FALSE(house.round
                         ? std::hypot(dx, dz) < house.half_x
                         : across < house.half_x && ahead < house.half_z)
            << plant.at.x << ", " << plant.at.z << " of seed " << seed;
      }
    }
  }
}

TEST(Paving, ARoadGoesOnFromEachWayIn) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::world::Land own = nanommo::LandOf(world, 0);
  const nanommo::Paved paved(own.town().paving());
  const float edge = own.town().radius();
  int met = 0;
  for (const nanommo::world::Road& road : own.roads()) {
    const nanommo::RoadStep start = nanommo::RoadPath(road).front();
    if (std::hypot(start.at.x, start.at.y) > edge + 5.0f) {
      continue;
    }
    ++met;
    EXPECT_GT(paved.Inside(start.at.x, start.at.y), 0.5f * road.width())
        << start.at.x << ", " << start.at.y;
    const Vector2 back = {start.at.x - start.way.x, start.at.y - start.way.y};
    EXPECT_GT(paved.Inside(back.x, back.y), 0.4f * road.width());
  }
  EXPECT_EQ(met, 4);
}

TEST(Paving, NoGrassGrowsThroughIt) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(world, 0));
  const nanommo::world::Land own = nanommo::LandOf(world, 0);
  const nanommo::Paved paved(own.town().paving());
  const nanommo::Meadow meadow(terrain, nanommo::BiomeOf(0).turf(), own, 0);
  const float half =
      static_cast<float>(meadow.side()) * nanommo::Meadow::kCell / 2.0f;
  int on_it = 0;
  float beside_it = 0.0f;
  for (int j = 0; j < meadow.side(); ++j) {
    for (int i = 0; i < meadow.side(); ++i) {
      const float x =
          (static_cast<float>(i) + 0.5f) * nanommo::Meadow::kCell - half;
      const float z =
          (static_cast<float>(j) + 0.5f) * nanommo::Meadow::kCell - half;
      const float inside = paved.Inside(x, z);
      const float cover =
          meadow.spots()[static_cast<std::size_t>(j * meadow.side() + i)].cover;
      if (inside > 0.5f) {
        ++on_it;
        EXPECT_EQ(cover, 0.0f) << x << ", " << z;
      } else if (inside < -2.0f && std::hypot(x, z) < 40.0f) {
        beside_it = std::max(beside_it, cover);
      }
    }
  }
  EXPECT_GT(on_it, 100);
  EXPECT_GT(beside_it, 0.2f);
}

TEST(Lamplight, FallsWithDistanceAndStopsAtAWall) {
  nanommo::Raised wall;
  const nanommo::Frame frame;
  nanommo::AddBox(wall.parts.solid, frame, {-4.0f, 0.0f, -0.3f},
                  {4.0f, 4.0f, 0.3f}, GRAY);
  const std::vector<nanommo::Raised> pieces = {wall};
  const nanommo::Lamplight light(pieces,
                                 {{.at = {0.0f, 2.5f, 2.0f}, .reach = 8.0f}});
  const Vector3 up = {0.0f, 1.0f, 0.0f};
  const float under = light.At({0.0f, 0.0f, 2.2f}, up).lamp;
  const float further = light.At({0.0f, 0.0f, 6.0f}, up).lamp;
  const float behind = light.At({0.0f, 0.0f, -2.0f}, up).lamp;
  EXPECT_GT(under, 0.3f);
  EXPECT_GT(under, 2.0f * further);
  EXPECT_GT(further, 0.0f);
  EXPECT_LT(behind, 0.25f * under);
  EXPECT_EQ(light.At({0.0f, 0.0f, 12.0f}, up).lamp, 0.0f);
}

TEST(Lamplight, KeepsTheLampsOfARoomInIt) {
  const nanommo::Lamplight light({},
                                 {{.at = {0.0f, 2.0f, 0.0f}, .indoors = true}});
  const Vector3 up = {0.0f, 1.0f, 0.0f};
  const Vector3 under = {0.0f, 0.0f, 0.0f};
  using Where = nanommo::Lamplight::Where;
  EXPECT_GT(light.At(under, up, Where::kIndoors).lamp, 0.3f);
  EXPECT_GT(light.At(under, up, Where::kDoorway).lamp, 0.3f);
  EXPECT_EQ(light.At(under, up, Where::kOutdoors).lamp, 0.0f);
}

TEST(Lamplight, SeesAsFarAsAWallAndPastItsEnd) {
  nanommo::Raised wall;
  nanommo::AddBox(wall.parts.solid, nanommo::Frame{}, {4.0f, 0.0f, -3.0f},
                  {4.6f, 4.0f, 3.0f}, GRAY);
  const std::vector<nanommo::Raised> pieces = {wall};
  const nanommo::Lamplight light(pieces, {});
  const nanommo::Sight sight = light.SightFrom({0.0f, 2.0f, 0.0f}, 8.0f);
  const std::size_t quarter = sight.size() / 4;
  EXPECT_NEAR(8.0f * sight[0], 4.0f, 0.3f);
  EXPECT_EQ(sight[quarter], 1.0f);
  EXPECT_EQ(sight[2 * quarter], 1.0f);
  EXPECT_EQ(light.SightFrom({0.0f, 5.0f, 0.0f}, 8.0f)[0], 1.0f);
}

TEST(Lamplight, IsShutInUnderEavesAndOpenOutside) {
  nanommo::Raised roof;
  nanommo::AddBox(roof.parts.solid, nanommo::Frame{}, {-3.0f, 2.0f, -3.0f},
                  {3.0f, 2.5f, 3.0f}, GRAY);
  const std::vector<nanommo::Raised> pieces = {roof};
  const nanommo::Lamplight light(pieces, {});
  const Vector3 up = {0.0f, 1.0f, 0.0f};
  EXPECT_GT(light.At({0.0f, 1.0f, 0.0f}, up).shut, 0.3f);
  EXPECT_LT(light.At({9.0f, 0.0f, 0.0f}, up).shut, 0.05f);
}
