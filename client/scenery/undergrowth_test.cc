#include "client/scenery/undergrowth.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include <gtest/gtest.h>
#include <raylib.h>
#include <raymath.h>

#include "client/platform/window.h"
#include "client/scenery/borderland.h"
#include "client/scenery/chunks.h"
#include "client/scenery/ground_paint.h"
#include "client/scenery/plants.h"
#include "client/scenery/roads.h"
#include "client/scenery/survey.h"
#include "common/content/content.h"
#include "common/content/continent.h"
#include "common/content/resources.h"
#include "common/content/scatter.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/sky_islands.h"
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

const nanommo::ResourceTable& Resources() {
  static const nanommo::ResourceTable resources =
      nanommo::ReadContent(NANOMMO_CONTENT)->resources;
  return resources;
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

TEST_P(EachLand, PlacesItsNodesWhereTheirPlantsGrewBefore) {
  const Seen seen(GetParam());
  const nanommo::world::Biome& biome = BiomeOf(seen.own);
  const nanommo::ResourceNodes nodes(seen.terrain, GetParam(), Resources());
  using Key = std::tuple<int, float, float>;
  std::set<Key> scenery;
  std::set<Key> harvested;
  for (const nanommo::Planted& plant : seen.planted) {
    (nodes.Harvests(plant.plant) ? harvested : scenery)
        .insert({plant.plant, plant.at.x, plant.at.z});
  }
  std::set<uint32_t> ids;
  std::size_t kept = 0;
  for (const nanommo::Planted& plant : nanommo::PlacePlants(
           seen.terrain, seen.survey, biome.plants(), {}, &nodes)) {
    const Key key{plant.plant, plant.at.x, plant.at.z};
    if (plant.node == 0) {
      ASSERT_EQ(scenery.erase(key), 1u);
      continue;
    }
    ASSERT_TRUE(ids.insert(plant.node).second);
    ASSERT_TRUE(nodes.Find(plant.node).has_value());
    kept += harvested.count(key);
  }
  EXPECT_TRUE(scenery.empty());
  EXPECT_GE(kept, harvested.size() * 95 / 100);
  EXPECT_LE(ids.size(), harvested.size() * 105 / 100);
}

INSTANTIATE_TEST_SUITE_P(Lands, EachLand, testing::Values(0, 1, 2, 3));

TEST(JoinedPlants, ToHarvestGrowInTheirOwnTile) {
  for (const nanommo::Terrain& tile : nanommo::JoinedTerrainsOf(World(), 1)) {
    const int land = tile.shape().join.land;
    const nanommo::world::Land own =
        nanommo::LandAt(nanommo::JoinedLandOf(World(), land), tile.middle());
    const nanommo::Borderland borderland(tile, land, World());
    const nanommo::Survey survey(tile, own, land, borderland);
    const nanommo::world::Biome& biome = BiomeOf(own);
    const nanommo::ResourceNodes nodes(tile, land, Resources());
    std::size_t grown = 0;
    for (int plant = 0; plant < biome.plants_size(); ++plant) {
      grown += nodes.Of(plant).size();
    }
    std::size_t kept = 0;
    std::size_t neighbors = 0;
    for (const nanommo::Planted& plant : nanommo::PlacePlants(
             tile, survey, biome.plants(), borderland, &nodes)) {
      neighbors += plant.plant >= biome.plants_size() ? 1 : 0;
      if (plant.node == 0) {
        continue;
      }
      ++kept;
      ASSERT_LT(plant.plant, biome.plants_size());
      const auto node = nodes.Find(plant.node);
      ASSERT_TRUE(node.has_value());
      EXPECT_EQ(node->at.x, plant.at.x);
      EXPECT_EQ(node->at.z, plant.at.z);
    }
    EXPECT_GT(neighbors, 0u);
    EXPECT_GT(kept, grown * 3 / 4);
    EXPECT_LT(kept, grown);
  }
}

TEST(Scatter, AStretchThatIsSkippedHasNoneOfThePlant) {
  const Seen seen(0);
  const auto to_tree = [](float, float) { return 1.0f; };
  for (const nanommo::world::Plant& plant : seen.plants) {
    nanommo::world::Plant anywhere = plant;
    anywhere.set_nearest(0.0f);
    anywhere.set_furthest(0.0f);
    const nanommo::Scatter scatter(seen.terrain, anywhere);
    int skipped = 0;
    for (int j = 0; j < scatter.across(); ++j) {
      for (int i = 0; i < scatter.across(); ++i) {
        if (!scatter.Grows(i - i % nanommo::Scatter::kStretch, j)) {
          ++skipped;
          ASSERT_FALSE(scatter.In(i, j, to_tree).has_value()) << plant.name();
        }
      }
    }
    EXPECT_GT(skipped, scatter.across() * scatter.across() / 4) << plant.name();
  }
}

TEST(Scatter, AStretchBesideTheFloatingIslandsHasNoGround) {
  const Seen seen(0);
  const nanommo::Terrain& islands = seen.terrain.sky()->ground();
  const float belt = nanommo::BeltHeight(islands, 0.0f);
  for (const nanommo::world::Plant& plant : seen.plants) {
    const nanommo::Scatter scatter(islands, plant);
    const auto to_tree = [&plant](float, float) { return plant.nearest(); };
    int grounded = 0;
    for (int j = 0; j < scatter.across(); ++j) {
      for (int i = 0; i < scatter.across(); ++i) {
        if (scatter.Grows(i - i % nanommo::Scatter::kStretch, j)) {
          ++grounded;
        } else if (const auto sprout = scatter.In(i, j, to_tree)) {
          ASSERT_FALSE(islands.HasGround(sprout->x, sprout->z)) << plant.name();
        }
      }
    }
    EXPECT_EQ(grounded > 0, belt >= plant.lowest() && belt <= plant.highest())
        << plant.name();
    EXPECT_LT(grounded, scatter.across() * scatter.across() / 2);
  }
}

TEST(Habitat, CoversTheShareItsDriftsAsksFor) {
  const Seen seen(0);
  nanommo::world::Plant plant;
  plant.set_name("clover");
  plant.set_spacing(1.0f);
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
  plant.set_spacing(1.0f);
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
  const float bridge_end = landing.z - 0.6f * landing.radius;
  int near = 0;
  int reeds = 0;
  for (const nanommo::Planted& plant : seen.planted) {
    const float out = seen.terrain.FromCrag(plant.at.x, plant.at.z);
    ASSERT_GT(out, 0.0f) << seen.plants[plant.plant].name() << " at "
                         << plant.at.x << ", " << plant.at.z;
    ASSERT_TRUE(storeys.GroundOpen(plant.at.x, plant.at.z));
    ASSERT_FALSE(storeys.Blocked(plant.at.x, plant.at.z, plant.at.y));
    ASSERT_FALSE(std::abs(plant.at.x - landing.x) < 3.0f &&
                 plant.at.z > crag.z && plant.at.z < bridge_end);
    near += out < crag.cliff + crag.lake + 40.0f ? 1 : 0;
    reeds += seen.plants[plant.plant].inland() ? 1 : 0;
  }
  EXPECT_GT(near, 500);
  EXPECT_GT(reeds, 50);
}

TEST(Undergrowth, BreaksAHarvestedNodeAndLetsItGrowBack) {
  const auto window = nanommo::Window::Create(
      "test", 64, 64, nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Seen seen(0);
  const nanommo::world::Biome& biome = BiomeOf(seen.own);
  const nanommo::ResourceNodes nodes(seen.terrain, 0, Resources());
  nanommo::ProgramPool programs;
  nanommo::Undergrowth undergrowth(programs, seen.terrain, seen.survey, biome,
                                   seen.own.town(), {}, &nodes);
  const auto planted = std::ranges::find_if(
      undergrowth.plants(),
      [](const nanommo::Planted& plant) { return plant.node != 0; });
  ASSERT_NE(planted, undergrowth.plants().end());
  const Vector3 at = planted->at;

  const auto near = undergrowth.NearestNode(at, 1.0f);
  ASSERT_TRUE(near.has_value());
  EXPECT_EQ(near->node, planted->node);
  EXPECT_FALSE(near->gone);
  const Ray down{{at.x, at.y + 10.0f, at.z}, {0.0f, -1.0f, 0.0f}};
  EXPECT_EQ(undergrowth.PickNode(down, at, 5.0f)->node, planted->node);
  const Vector3 away{at.x + 50.0f, at.y, at.z};
  EXPECT_FALSE(undergrowth.PickNode(down, away, 5.0f).has_value());

  undergrowth.set_harvested({planted->node}, true);
  EXPECT_FALSE(undergrowth.NearestNode(at, 0.01f).has_value());
  EXPECT_TRUE(undergrowth.NodeOf(planted->node)->gone);

  undergrowth.set_harvested({}, true);
  EXPECT_EQ(undergrowth.NearestNode(at, 0.01f)->node, planted->node);
  EXPECT_FALSE(undergrowth.NodeOf(0).has_value());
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
        EXPECT_LT(near.size() / 3, 1000u) << plant.name();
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

TEST(GroundPaint, HasTheTurfAndTheRockOfAHillApart) {
  const Seen seen(0);
  nanommo::Look look{};
  look.grass = {106, 162, 70, 255};
  look.rock = {128, 120, 112, 255};
  look.belts = {.rock = 12.0f, .snow = 40.0f};
  const nanommo::GroundPaint paint(seen.terrain, look, BiomeOf(seen.own),
                                   seen.survey);
  int greener = 0;
  int bare = 0;
  for (int j = 0; j <= seen.terrain.cells(); ++j) {
    for (int i = 0; i <= seen.terrain.cells(); ++i) {
      const nanommo::Slope& slope = paint.SlopeAt(i, j);
      if (seen.terrain.Corner(i, j) < 6.0f || slope.bare < 1.0f) {
        continue;
      }
      ++bare;
      greener += (slope.turf.g - slope.turf.r) - (slope.rock.g - slope.rock.r);
      EXPECT_EQ(ColorToInt(paint.At(i, j)), ColorToInt(slope.rock));
    }
  }
  EXPECT_GT(bare, 50);
  EXPECT_GT(greener, 5 * bare);
}

}  // namespace

TEST(Plants, LogsShowRingsWhereTheyEnd) {
  for (const nanommo::world::Biome& biome : World().biomes()) {
    for (const nanommo::world::Plant& plant : biome.plants()) {
      if (!plant.has_log()) {
        continue;
      }
      int sawn = 0;
      for (const nanommo::PlantCorner& corner :
           nanommo::GrowPlant(plant, 2, false)) {
        if (corner.grain.x < 256.0f) {
          EXPECT_EQ(corner.marks, 0.0f) << plant.name();
          continue;
        }
        ++sawn;
        EXPECT_GT(corner.grain.x, 320.0f) << plant.name();
        EXPECT_LT(corner.grain.x, 384.0f) << plant.name();
        EXPECT_LT(std::abs(corner.grain.y), 0.6f) << plant.name();
        EXPECT_EQ(corner.marks, plant.glow() > 0.0f ? nanommo::kGlowing : 0.0f)
            << plant.name();
      }
      EXPECT_EQ(sawn, plant.log().standing() ? 30 : 60) << plant.name();
    }
  }
}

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
