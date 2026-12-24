#include "client/scenery/undergrowth.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <raylib.h>
#include <raymath.h>

#include "client/scenery/chunks.h"
#include "client/scenery/ground_paint.h"
#include "client/scenery/plants.h"
#include "client/scenery/roads.h"
#include "client/scenery/survey.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

const nanommo::world::World& World() {
  static const nanommo::world::World world =
      *nanommo::ReadWorld(NANOMMO_CONTENT);
  return world;
}

const nanommo::world::Biome& BiomeOf(const nanommo::world::Land& land) {
  return *std::ranges::find(World().biomes(), land.biome(),
                            &nanommo::world::Biome::name);
}

struct Seen {
  explicit Seen(int land)
      : own(nanommo::LandOf(World(), land)),
        terrain(1 + own.seed(), nanommo::ShapeOf(World(), land)),
        survey(terrain, own, land),
        plants(BiomeOf(own).plants()),
        planted(nanommo::PlacePlants(terrain, survey, plants)) {}

  nanommo::world::Land own;
  nanommo::Terrain terrain;
  nanommo::Survey survey;
  google::protobuf::RepeatedPtrField<nanommo::world::Plant> plants;
  std::vector<nanommo::Planted> planted;
};

float FromBarkOrBoulder(const nanommo::Terrain& terrain, float x, float z) {
  float nearest = 100.0f;
  for (const nanommo::Tree& tree : terrain.trees()) {
    const float bark =
        nanommo::Terrain::TrunkReach(tree) - nanommo::Terrain::kTrunk / 2.0f;
    nearest = std::min(nearest, std::hypot(tree.x - x, tree.z - z) - bark);
  }
  for (const nanommo::Rock& rock : terrain.rocks()) {
    nearest =
        std::min(nearest, std::hypot(rock.x - x, rock.z - z) - rock.size / 4);
  }
  return nearest;
}

TEST(Verges, GrowAlongTheWallAndOffTheWaysIn) {
  const Seen seen(0);
  const std::vector<nanommo::Planted> verges =
      nanommo::PlaceVerges(seen.terrain, seen.own.town(), seen.plants);
  EXPECT_GT(verges.size(), 100u);
  const nanommo::Town& town = seen.terrain.shape().town;
  for (const nanommo::Planted& plant : verges) {
    const float x = plant.at.x;
    const float z = plant.at.z;
    const float past = std::abs(std::hypot(x, z) - seen.terrain.TownEdge(x, z));
    EXPECT_GT(past, town.wall_out);
    EXPECT_LT(past, town.wall_out + 1.2f);
    EXPECT_GT(std::min(std::abs(x), std::abs(z)), town.way_in / 2.0f);
    EXPECT_TRUE(seen.terrain.Walkable(x, z));
  }
  EXPECT_TRUE(
      nanommo::PlaceVerges(seen.terrain, nanommo::world::Town(), seen.plants)
          .empty());
}

class EachLand : public testing::TestWithParam<int> {};

TEST_P(EachLand, GrowsTheSameEachTime) {
  const Seen once(GetParam());
  const Seen again(GetParam());
  ASSERT_EQ(once.planted.size(), again.planted.size());
  for (std::size_t k = 0; k < once.planted.size(); ++k) {
    EXPECT_EQ(once.planted[k].at.x, again.planted[k].at.x);
    EXPECT_EQ(once.planted[k].at.z, again.planted[k].at.z);
    EXPECT_EQ(once.planted[k].color, again.planted[k].color);
  }
}

TEST_P(EachLand, HasSomeOfEachOfItsPlants) {
  const Seen seen(GetParam());
  std::vector<int> grown(seen.plants.size());
  for (const nanommo::Planted& plant : seen.planted) {
    ++grown[plant.plant];
  }
  for (int k = 0; k < seen.plants.size(); ++k) {
    EXPECT_GT(grown[k], 4) << seen.plants[k].name();
  }
}

TEST_P(EachLand, KeepsPlantsWithinTheirBounds) {
  const Seen seen(GetParam());
  for (const nanommo::Planted& plant : seen.planted) {
    const nanommo::world::Plant& kind = seen.plants[plant.plant];
    ASSERT_LT(std::abs(plant.at.x), seen.terrain.half_size());
    ASSERT_LT(std::abs(plant.at.z), seen.terrain.half_size());
    ASSERT_NEAR(plant.at.y, seen.terrain.Height(plant.at.x, plant.at.z), 1e-4f);
    ASSERT_GE(plant.at.y, kind.lowest()) << kind.name();
    ASSERT_LE(plant.at.y, kind.highest()) << kind.name();
    ASSERT_LT(Vector2Length(plant.slope), 1.5f) << kind.name();
    const float size = plant.scale * nanommo::UsualSize(kind);
    ASSERT_GE(size, kind.size().smallest() - 1e-4f) << kind.name();
    ASSERT_LE(size, kind.size().smallest() + kind.size().spread() + 1e-4f)
        << kind.name();
  }
}

TEST_P(EachLand, KeepsPlantsOffWhatStandsAndRunsOnIt) {
  const Seen seen(GetParam());
  std::vector<std::vector<nanommo::RoadStep>> roads;
  for (const nanommo::world::Road& road : seen.own.roads()) {
    roads.push_back(nanommo::RoadPath(road));
  }
  for (const nanommo::Planted& plant : seen.planted) {
    const float x = plant.at.x;
    const float z = plant.at.z;
    if (!seen.terrain.GroundFree(x, z) &&
        plant.at.y >= -seen.terrain.shape().wading) {
      EXPECT_GT(FromBarkOrBoulder(seen.terrain, x, z), 0.0f)
          << seen.plants[plant.plant].name() << " at " << x << " " << z;
    }
    if (seen.terrain.town() > 0.0f) {
      ASSERT_GT(std::hypot(x, z), seen.terrain.TownEdge(x, z)) << x << " " << z;
    }
    for (const nanommo::Gate& gate : nanommo::Gates()) {
      if (gate.land == GetParam()) {
        ASSERT_GT(std::hypot(x - gate.place.x, z - gate.place.z), 5.5f);
      }
    }
    for (int k = 0; k < seen.own.roads_size(); ++k) {
      for (const nanommo::RoadStep& step : roads[k]) {
        ASSERT_GT(std::hypot(x - step.at.x, z - step.at.y),
                  0.5f * seen.own.roads(k).width() - 0.3f)
            << seen.plants[plant.plant].name() << " at " << x << " " << z;
      }
    }
  }
}

INSTANTIATE_TEST_SUITE_P(Lands, EachLand, testing::Values(0, 1, 2, 3));

TEST(Habitat, CoversTheShareItsDriftsAsksFor) {
  const Seen seen(0);
  nanommo::world::Plant plant;
  plant.set_name("clover");
  plant.set_lowest(-100.0f);
  plant.set_highest(100.0f);
  plant.set_drift(14.0f);
  float before = 0.0f;
  for (const float drifts : {0.1f, 0.3f, 0.6f}) {
    plant.set_drifts(drifts);
    const nanommo::Habitat habitat(seen.terrain, seen.survey, plant);
    float sum = 0.0f;
    int samples = 0;
    for (float z = -200.0f; z < 200.0f; z += 5.0f) {
      for (float x = -200.0f; x < 200.0f; x += 5.0f) {
        sum += habitat.At(x, z);
        ++samples;
      }
    }
    EXPECT_NEAR(sum / static_cast<float>(samples), drifts, 0.09f);
    EXPECT_GT(sum, before);
    before = sum;
  }
}

TEST(Habitat, FollowsTreesAndFreshWater) {
  const Seen seen(0);
  nanommo::world::Plant plant;
  plant.set_name("fern");
  plant.set_lowest(-100.0f);
  plant.set_highest(100.0f);
  const nanommo::Tree& tree = seen.terrain.trees().front();
  const float by = tree.x + nanommo::Terrain::TrunkReach(tree) + 0.8f;
  EXPECT_EQ(nanommo::Habitat(seen.terrain, seen.survey, plant).At(by, tree.z),
            1.0f);
  plant.set_nearest(8.0f);
  EXPECT_EQ(nanommo::Habitat(seen.terrain, seen.survey, plant).At(by, tree.z),
            0.0f);
  plant.set_nearest(0.0f);
  plant.set_furthest(3.0f);
  EXPECT_EQ(nanommo::Habitat(seen.terrain, seen.survey, plant).At(by, tree.z),
            1.0f);
  plant.set_furthest(0.0f);
  plant.set_inland(true);
  const nanommo::Habitat inland(seen.terrain, seen.survey, plant);
  EXPECT_EQ(inland.At(-51.0f, -11.0f), 1.0f);
  EXPECT_EQ(inland.At(78.0f, 8.0f), 0.0f);
}

TEST(Plants, KeepOffACastleAndGrowByTheLakeRoundIt) {
  const Seen seen(nanommo::LandNamed("Candlemere"));
  const nanommo::Crag& crag = seen.terrain.shape().crag;
  const nanommo::Storeys& storeys = *seen.terrain.storeys();
  const nanommo::Pad& landing = seen.terrain.shape().pads.front();
  int near = 0;
  int reeds = 0;
  for (const nanommo::Planted& plant : seen.planted) {
    const float out = seen.terrain.FromCrag(plant.at.x, plant.at.z);
    ASSERT_GT(out, 0.0f) << seen.plants[plant.plant].name() << " at "
                         << plant.at.x << ", " << plant.at.z;
    ASSERT_TRUE(storeys.GroundOpen(plant.at.x, plant.at.z));
    ASSERT_FALSE(storeys.Blocked(plant.at.x, plant.at.z, plant.at.y));
    ASSERT_FALSE(std::abs(plant.at.x - landing.x) < 3.0f &&
                 plant.at.z > crag.z && plant.at.z < landing.z);
    near += out < crag.cliff + crag.lake + 40.0f ? 1 : 0;
    reeds += seen.plants[plant.plant].inland() ? 1 : 0;
  }
  EXPECT_GT(near, 500);
  EXPECT_GT(reeds, 50);
}

TEST(FocusOf, IsWhatTheCameraFollowsWithinItsReach) {
  Camera3D camera{.position = {1.0f, 2.0f, 3.0f},
                  .target = {1.0f, 2.0f, 11.0f},
                  .up = {0.0f, 1.0f, 0.0f}};
  EXPECT_FLOAT_EQ(nanommo::FocusOf(camera).z, 11.0f);
  camera.target.z = 3.0f + nanommo::kFocusReach;
  EXPECT_FLOAT_EQ(nanommo::FocusOf(camera).z, camera.target.z);
  camera.target.z = 103.0f;
  EXPECT_FLOAT_EQ(nanommo::FocusOf(camera).z, 3.0f);
  camera.target = camera.position;
  EXPECT_FLOAT_EQ(nanommo::FocusOf(camera).z, 3.0f);
}

TEST(Plants, GrowWithinTheirSizeAndMakeDoWithLessFromAfar) {
  for (const nanommo::world::Biome& biome : World().biomes()) {
    for (const nanommo::world::Plant& plant : biome.plants()) {
      for (const uint32_t seed : {1u, 2u, 3u}) {
        const auto near = nanommo::GrowPlant(plant, seed, false);
        const auto far = nanommo::GrowPlant(plant, seed, true);
        ASSERT_FALSE(near.empty()) << plant.name();
        ASSERT_FALSE(far.empty()) << plant.name();
        EXPECT_EQ(near.size() % 3, 0u) << plant.name();
        EXPECT_LE(far.size(), near.size()) << plant.name();
        EXPECT_LT(near.size() / 3, 700u) << plant.name();
        const float room =
            1.6f * std::max(nanommo::UsualSize(plant), plant.litter().across());
        for (const nanommo::PlantCorner& corner : near) {
          ASSERT_FALSE(std::isnan(Vector3Length(corner.normal)))
              << plant.name();
          ASSERT_LT(Vector3Length(corner.at), room + 0.4f) << plant.name();
          ASSERT_GT(corner.at.y, -0.25f * nanommo::UsualSize(plant) - 0.05f)
              << plant.name();
        }
      }
    }
  }
}

TEST(NearestLights, FadeBeforeAnotherTakesTheirTurn) {
  const auto at = [](float x) {
    return nanommo::PlantLight{.at = {x, 0.0f, 0.0f}, .glow = 1.0f};
  };
  const std::vector<nanommo::PlantLight> lights = {at(9.0f), at(1.0f), at(8.9f),
                                                   at(60.0f)};
  const std::vector<nanommo::PlantLight> two =
      nanommo::NearestLights(lights, {}, 2);
  ASSERT_EQ(two.size(), 2u);
  EXPECT_EQ(two[0].at.x, 1.0f);
  EXPECT_EQ(two[0].glow, 1.0f);
  EXPECT_EQ(two[1].at.x, 8.9f);
  EXPECT_LT(two[1].glow, 0.05f);
  const std::vector<nanommo::PlantLight> all =
      nanommo::NearestLights(lights, {}, 8);
  ASSERT_EQ(all.size(), 3u);
  EXPECT_EQ(all[1].glow, 1.0f);
}

TEST(GroundPaint, PutsARoadOnTheGround) {
  const Seen seen(0);
  const nanommo::world::Biome& biome = BiomeOf(seen.own);
  nanommo::Look look{};
  look.grass = {106, 162, 70, 255};
  look.sand = {214, 196, 140, 255};
  look.rock = {128, 120, 112, 255};
  look.snow = {238, 240, 245, 255};
  const nanommo::GroundPaint bare(seen.terrain, look);
  const nanommo::GroundPaint paint(seen.terrain, look, biome, seen.survey);
  ASSERT_FALSE(seen.own.roads().empty());
  int painted = 0;
  for (const nanommo::RoadStep& step : nanommo::RoadPath(seen.own.roads(0))) {
    const auto cell = [&](float at) {
      return static_cast<int>(std::lround((at + seen.terrain.half_size()) /
                                          nanommo::Terrain::kCell));
    };
    const Color on = paint.At(cell(step.at.x), cell(step.at.y));
    const Color earth = GetColor(seen.own.roads(0).earth());
    const Color was = bare.At(cell(step.at.x), cell(step.at.y));
    if (std::abs(on.g - earth.g) < std::abs(was.g - earth.g)) {
      ++painted;
    }
  }
  EXPECT_GT(painted, 20);
}

}  // namespace

TEST(Plants, LogsKeepTheirShapeFromAfar) {
  int logs = 0;
  for (const nanommo::world::Biome& biome : World().biomes()) {
    for (const nanommo::world::Plant& plant : biome.plants()) {
      if (!plant.has_log()) {
        continue;
      }
      ++logs;
      const auto near = nanommo::GrowPlant(plant, 2, false);
      const auto far = nanommo::GrowPlant(plant, 2, true);
      ASSERT_EQ(near.size(), far.size()) << plant.name();
      for (std::size_t k = 0; k < near.size(); ++k) {
        ASSERT_EQ(Vector3Distance(near[k].at, far[k].at), 0.0f) << plant.name();
      }
    }
  }
  EXPECT_GT(logs, 3);
}
