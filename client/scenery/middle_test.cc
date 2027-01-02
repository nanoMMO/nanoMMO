#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <span>
#include <vector>

#include <gtest/gtest.h>
#include <raylib.h>
#include <raymath.h>

#include "client/render/triangles.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/brooks.h"
#include "client/scenery/buildings.h"
#include "client/scenery/campfires.h"
#include "client/scenery/canyon_fires.h"
#include "client/scenery/canyons.h"
#include "client/scenery/castle/court_trees.h"
#include "client/scenery/castle/courts.h"
#include "client/scenery/castle/ivy.h"
#include "client/scenery/castle/model.h"
#include "client/scenery/crossing.h"
#include "client/scenery/flocks.h"
#include "client/scenery/footbridge.h"
#include "client/scenery/furrows.h"
#include "client/scenery/ground.h"
#include "client/scenery/ground_map.h"
#include "client/scenery/ground_paint.h"
#include "client/scenery/landmarks.h"
#include "client/scenery/lilies.h"
#include "client/scenery/low_clouds.h"
#include "client/scenery/meadow.h"
#include "client/scenery/palisade.h"
#include "client/scenery/paving.h"
#include "client/scenery/roads.h"
#include "client/scenery/rocks.h"
#include "client/scenery/sea.h"
#include "client/scenery/sky_land.h"
#include "client/scenery/stone_wall.h"
#include "client/scenery/survey.h"
#include "client/scenery/terminals.h"
#include "client/scenery/trees.h"
#include "client/scenery/undergrowth.h"
#include "client/scenery/waymarks.h"
#include "common/content/castle.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/sky_islands.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace nanommo {
namespace {

// Meters. A tile away on both axes, to tell one mixed up from the other.
constexpr Place kMiddle{.x = -512.0f, .z = 512.0f};
constexpr float kClose = 3e-3f;
// Of 255.
constexpr int kAlike = 3;

const world::World& TheWorld() {
  static const world::World world = *ReadWorld(NANOMMO_CONTENT);
  return world;
}

bool Alike(Color a, Color b) {
  return std::abs(a.r - b.r) <= kAlike && std::abs(a.g - b.g) <= kAlike &&
         std::abs(a.b - b.b) <= kAlike && std::abs(a.a - b.a) <= 1;
}

/// Whether `moved` is `home`, a tile away.
bool Beside(Vector3 home, Vector3 moved) {
  return std::abs(home.x + kMiddle.x - moved.x) < kClose &&
         std::abs(home.y - moved.y) < kClose &&
         std::abs(home.z + kMiddle.z - moved.z) < kClose;
}
bool Beside(Vector2 home, Vector2 moved) {
  return Beside(Vector3{home.x, 0.0f, home.y}, Vector3{moved.x, 0.0f, moved.y});
}

// Gates() has them in the world, where they don't move with this middle.
constexpr int kWithoutGates = -1;

/// A land around a middle, with what the client works out for the scene before
/// it needs a window.
struct Scene {
  Scene(int land, Place middle)
      : terrain(1 + Lands()[land].seed, ShapeOf(TheWorld(), land), middle),
        own(LandAt(LandOf(TheWorld(), land), middle)),
        look(LookOf(land)),
        survey(terrain, own, kWithoutGates),
        brooks(BrooksOf(terrain, survey)) {
    survey.Add(brooks);
  }

  Terrain terrain;
  world::Land own;
  Look look;
  Survey survey;
  std::vector<Brook> brooks;
};

class MiddleTest : public ::testing::TestWithParam<int> {
 protected:
  /// The same number of faces, in the same colors, but for a few in a hundred
  /// thousand that the last bit of a float turned.
  static void SameFaces(const std::vector<Face>& home,
                        const std::vector<Face>& moved) {
    ASSERT_EQ(moved.size(), home.size());
    std::size_t others = 0;
    for (std::size_t k = 0; k < home.size(); ++k) {
      others += Beside(home[k].a, moved[k].a) &&
                        Beside(home[k].b, moved[k].b) &&
                        Beside(home[k].c, moved[k].c) &&
                        Alike(home[k].color, moved[k].color)
                    ? 0
                    : 1;
    }
    EXPECT_LE(others, home.size() / 1000) << "of " << home.size();
  }

  static const world::Biome& Biome() { return BiomeOf(GetParam()); }

  const Scene home_{GetParam(), {}};
  const Scene moved_{GetParam(), kMiddle};
};

TEST_P(MiddleTest, HasTheSameSurvey) {
  ASSERT_EQ(moved_.survey.side(), home_.survey.side());
  const float half = home_.terrain.half_size();
  int others = 0;
  for (float x = 0.5f - half; x < half; x += 1.0f) {
    for (float z = 0.5f - half; z < half; z += 1.0f) {
      const Place at = moved_.terrain.InWorld({.x = x, .z = z});
      const Survey& home = home_.survey;
      const Survey& moved = moved_.survey;
      others += moved.Free(at.x, at.z) == home.Free(x, z) &&
                        moved.earth(at.x, at.z) == home.earth(x, z)
                    ? 0
                    : 1;
      // In steps of 1/15 m.
      ASSERT_NEAR(moved.ToTree(at.x, at.z), home.ToTree(x, z), 0.07f);
      ASSERT_NEAR(moved.ToRoad(at.x, at.z), home.ToRoad(x, z), 0.07f);
      ASSERT_NEAR(moved.ToWater(at.x, at.z), home.ToWater(x, z), 0.07f);
    }
  }
  EXPECT_LE(others, 10);
}

TEST_P(MiddleTest, HasTheSameColorsOnItsGround) {
  GroundPaint home(home_.terrain, home_.look, Biome(), home_.survey);
  GroundPaint moved(moved_.terrain, moved_.look, Biome(), moved_.survey);
  if (home_.own.has_canyons()) {
    home.AddRock(home_.terrain, home_.own.canyons());
    moved.AddRock(moved_.terrain, moved_.own.canyons());
  }
  const Soil home_soil(home_.terrain, home, Paved(home_.own),
                       EarthOf(home_.look));
  const Soil moved_soil(moved_.terrain, moved, Paved(moved_.own),
                        EarthOf(moved_.look));
  int others = 0;
  for (int j = 0; j <= home_.terrain.cells(); ++j) {
    for (int i = 0; i <= home_.terrain.cells(); ++i) {
      others += Alike(moved.At(i, j), home.At(i, j)) &&
                        Alike(moved_soil.CornerColor(i, j),
                              home_soil.CornerColor(i, j))
                    ? 0
                    : 1;
      const Vector3 up = GroundNormal(home_.terrain, i, j);
      ASSERT_LT(Vector3Distance(GroundNormal(moved_.terrain, i, j), up), 1e-3f);
      ASSERT_LT(
          Vector3Distance(moved_soil.CornerUp(i, j), home_soil.CornerUp(i, j)),
          1e-3f);
      const Place at = home_.terrain.CornerAt(i, j);
      const Place there = moved_.terrain.CornerAt(i, j);
      ASSERT_TRUE(Alike(PatchyGroundColor(home_.terrain, home_.look,
                                          {at.x, 0.0f, at.z}, up.y),
                        PatchyGroundColor(moved_.terrain, moved_.look,
                                          {there.x, 0.0f, there.z}, up.y)));
    }
  }
  EXPECT_LE(others, 10);
}

TEST_P(MiddleTest, HasTheSamePlants) {
  const std::vector<Planted> home =
      PlacePlants(home_.terrain, home_.survey, Biome().plants());
  const std::vector<Planted> moved =
      PlacePlants(moved_.terrain, moved_.survey, Biome().plants());
  // The last bit of a float can let one more or one less grow by a trunk.
  std::size_t others = 0;
  for (std::size_t k = 0, m = 0; k < home.size() && m < moved.size();) {
    if (Beside(home[k].at, moved[m].at)) {
      ASSERT_EQ(moved[m].plant, home[k].plant);
      ASSERT_EQ(moved[m].color, home[k].color);
      ASSERT_NEAR(moved[m].yaw, home[k].yaw, 1e-3f);
      ASSERT_NEAR(moved[m].scale, home[k].scale, 1e-3f);
      ++k;
      ++m;
      continue;
    }
    ++others;
    const bool more =
        m + 1 < moved.size() && Beside(home[k].at, moved[m + 1].at);
    (more ? m : k) += 1;
  }
  EXPECT_LE(others, 3u);
}

TEST_P(MiddleTest, HasTheSameTreesAndRocks) {
  const auto grown = [](const Scene& scene, const Tree& tree) {
    const int kinds = static_cast<int>(scene.own.wild().size());
    return GrowWildTree(tree.wild < kinds
                            ? scene.own.wild(tree.wild)
                            : scene.own.old_wood().wild(tree.wild - kinds),
                        tree, scene.terrain)
        .faces;
  };
  for (std::size_t k = 0; k < home_.terrain.trees().size(); k += 20) {
    const Tree& tree = home_.terrain.trees()[k];
    if (tree.wild >= 0) {
      SameFaces(grown(home_, tree), grown(moved_, moved_.terrain.trees()[k]));
    }
  }
  for (std::size_t k = 0; k < home_.terrain.rocks().size(); k += 20) {
    const Rock& home = home_.terrain.rocks()[k];
    const Rock& moved = moved_.terrain.rocks()[k];
    ASSERT_EQ(moved.seed, home.seed);
    const Vector3 corner{0.4f, 0.3f, -0.4f};
    ASSERT_TRUE(
        Beside(Vector3Transform(corner, RockTransform(home, home_.terrain)),
               Vector3Transform(corner, RockTransform(moved, moved_.terrain))));
  }
}

TEST_P(MiddleTest, HasTheSameGrass) {
  const Meadow home(home_.terrain, Biome().turf(), home_.own, kWithoutGates,
                    home_.brooks);
  const Meadow moved(moved_.terrain, Biome().turf(), moved_.own, kWithoutGates,
                     moved_.brooks);
  ASSERT_EQ(moved.spots().size(), home.spots().size());
  int others = 0;
  for (std::size_t k = 0; k < home.spots().size(); ++k) {
    const Meadow::Spot& one = home.spots()[k];
    const Meadow::Spot& other = moved.spots()[k];
    others += std::abs(other.cover - one.cover) < 0.01f &&
                      std::abs(other.tall - one.tall) < 0.01f &&
                      std::abs(other.vigor - one.vigor) < 0.01f &&
                      std::abs(other.wood - one.wood) < 0.01f
                  ? 0
                  : 1;
  }
  EXPECT_LE(others, std::ssize(home.spots()) / 10000);
  for (float x = -200.0f; x < 200.0f; x += 7.3f) {
    const Place at = moved_.terrain.InWorld({.x = x, .z = -0.6f * x});
    EXPECT_NEAR(moved.At(at.x, at.z).cover, home.At(x, -0.6f * x).cover, 0.01f);
  }
}

TEST_P(MiddleTest, HasTheSameWater) {
  ASSERT_EQ(moved_.brooks.size(), home_.brooks.size());
  for (std::size_t k = 0; k < home_.brooks.size(); ++k) {
    const std::vector<Brook::Step>& home = home_.brooks[k].steps;
    const std::vector<Brook::Step>& moved = moved_.brooks[k].steps;
    ASSERT_EQ(moved.size(), home.size());
    for (std::size_t s = 0; s < home.size(); ++s) {
      ASSERT_TRUE(Beside(home[s].at, moved[s].at));
      ASSERT_NEAR(moved[s].left, home[s].left, kClose);
    }
  }
  const std::vector<BoundingBox> home = Waters(home_.terrain);
  const std::vector<BoundingBox> moved = Waters(moved_.terrain);
  ASSERT_EQ(moved.size(), home.size());
  for (std::size_t k = 0; k < home.size(); ++k) {
    EXPECT_TRUE(Beside(home[k].min, moved[k].min));
    EXPECT_TRUE(Beside(home[k].max, moved[k].max));
  }
  const std::vector<Lily> lilies = PlaceLilies(home_.terrain, home_.own.lake());
  const std::vector<Lily> others =
      PlaceLilies(moved_.terrain, moved_.own.lake());
  ASSERT_EQ(others.size(), lilies.size());
  for (std::size_t k = 0; k < lilies.size(); ++k) {
    EXPECT_TRUE(Beside(lilies[k].home, others[k].home));
    EXPECT_EQ(others[k].yaw, lilies[k].yaw);
  }
}

TEST_P(MiddleTest, HasTheSameFlocksCloudsAndFires) {
  const auto flocks = [](const Scene& scene) {
    return Flocks(scene.terrain, scene.survey, {}, Biome(), Shader{}).flocks();
  };
  const std::vector<Flocks::Flock> home = flocks(home_);
  const std::vector<Flocks::Flock> moved = flocks(moved_);
  ASSERT_EQ(moved.size(), home.size());
  for (std::size_t k = 0; k < home.size(); ++k) {
    EXPECT_TRUE(Beside(home[k].home, moved[k].home));
  }
  const std::vector<LowClouds::Spot> clouds = LowClouds::Spots(home_.terrain);
  const std::vector<LowClouds::Spot> others = LowClouds::Spots(moved_.terrain);
  for (std::size_t k = 0; k < clouds.size(); ++k) {
    EXPECT_TRUE(Beside(clouds[k].at, others[k].at));
  }
  const auto fires = [](const Scene& scene) {
    std::vector<Vector3> at = CampfireSpots(scene.terrain, scene.own.town());
    if (scene.own.has_canyons()) {
      for (const Frame& fire : FiresOf(scene.terrain, scene.own.canyons())) {
        at.push_back(fire.origin);
      }
    }
    return at;
  };
  // Meters. The bends of a way can move the fires along the wall by a step.
  constexpr float kStep = 1.5f;
  const std::vector<Vector3> lit = fires(home_);
  const std::vector<Vector3> burning = fires(moved_);
  ASSERT_EQ(burning.size(), lit.size());
  for (std::size_t k = 0; k < lit.size(); ++k) {
    const Vector3 there{lit[k].x + kMiddle.x, lit[k].y, lit[k].z + kMiddle.z};
    EXPECT_LT(Vector3Distance(there, burning[k]), kStep);
  }
}

TEST_P(MiddleTest, HasTheSamePuddles) {
  constexpr int kAcross = 256;
  const std::vector<GroundSpot> home = SpotsOf(home_.terrain, {}, kAcross);
  const std::vector<GroundSpot> moved = SpotsOf(moved_.terrain, {}, kAcross);
  ASSERT_EQ(moved.size(), home.size());
  for (std::size_t k = 0; k < home.size(); ++k) {
    ASSERT_NEAR(moved[k].puddle, home[k].puddle, 0.01f);
    ASSERT_NEAR(moved[k].height, home[k].height, 0.01f);
    ASSERT_NEAR(moved[k].hollow, home[k].hollow, 0.01f);
  }
}

TEST_P(MiddleTest, HasTheSameRoads) {
  std::vector<Lantern> home = RoadLanterns(home_.terrain, home_.own);
  std::ranges::copy(BridgeLanterns(home_.terrain, home_.own),
                    std::back_inserter(home));
  std::vector<Lantern> moved = RoadLanterns(moved_.terrain, moved_.own);
  std::ranges::copy(BridgeLanterns(moved_.terrain, moved_.own),
                    std::back_inserter(moved));
  ASSERT_EQ(moved.size(), home.size());
  for (std::size_t k = 0; k < home.size(); ++k) {
    EXPECT_TRUE(Beside(home[k].foot, moved[k].foot));
    EXPECT_TRUE(Beside(home[k].flame, moved[k].flame));
    SameFaces(BuildLantern(home[k]).solid, BuildLantern(moved[k]).solid);
  }
  const std::vector<Footbridge> bridges =
      BuildFootbridges(home_.terrain, home_.own);
  const std::vector<Footbridge> others =
      BuildFootbridges(moved_.terrain, moved_.own);
  ASSERT_EQ(others.size(), bridges.size());
  for (std::size_t k = 0; k < bridges.size(); ++k) {
    SameFaces(bridges[k].parts.solid, others[k].parts.solid);
  }
}

TEST_P(MiddleTest, HasTheSameTown) {
  const std::vector<Placed> home =
      PlaceBuildings(home_.terrain, home_.own.town());
  const std::vector<Placed> moved =
      PlaceBuildings(moved_.terrain, moved_.own.town());
  ASSERT_EQ(moved.size(), home.size());
  for (std::size_t k = 0; k < home.size(); ++k) {
    EXPECT_TRUE(Beside(home[k].frame.origin, moved[k].frame.origin));
    EXPECT_EQ(moved[k].quirks, home[k].quirks);
  }
  const Townscape town = RaiseTown(home_.terrain, home, home_.own.town());
  const Townscape other = RaiseTown(moved_.terrain, moved, moved_.own.town());
  ASSERT_EQ(other.pieces.size(), town.pieces.size());
  for (std::size_t k = 0; k < town.pieces.size(); ++k) {
    EXPECT_TRUE(Beside(town.pieces[k].at, other.pieces[k].at));
    SameFaces(town.pieces[k].parts.solid, other.pieces[k].parts.solid);
    SameFaces(town.pieces[k].parts.fine, other.pieces[k].parts.fine);
  }
  const std::vector<WallPiece> stones =
      StoneWall(home_.terrain, home_.own.town());
  const std::vector<WallPiece> others =
      StoneWall(moved_.terrain, moved_.own.town());
  ASSERT_EQ(others.size(), stones.size());
  // The dice of a stone are thrown by the centimeters along the wall, where the
  // last bit of a float throws a few of them anew.
  int home_faces = 0;
  int other_faces = 0;
  for (std::size_t k = 0; k < stones.size(); ++k) {
    EXPECT_TRUE(Beside(stones[k].at, others[k].at));
    home_faces += static_cast<int>(stones[k].stones.size());
    other_faces += static_cast<int>(others[k].stones.size());
  }
  EXPECT_LE(std::abs(other_faces - home_faces), home_faces / 200);
  EXPECT_EQ(Palisade(moved_.terrain, moved_.own.town()).size(),
            Palisade(home_.terrain, home_.own.town()).size());
}

TEST_P(MiddleTest, HasTheSameCastle) {
  if (!home_.own.has_castle()) {
    return;
  }
  const std::vector<Raised> trees = CourtTrees(home_.own, {}, home_.look.trees);
  const std::vector<Raised> others =
      CourtTrees(home_.own, kMiddle, home_.look.trees);
  ASSERT_EQ(others.size(), trees.size());
  for (std::size_t k = 0; k < trees.size(); ++k) {
    EXPECT_TRUE(Beside(trees[k].at, others[k].at));
    SameFaces(trees[k].parts.solid, others[k].parts.solid);
  }
  const std::vector<IvyPatch> ivy = CastleIvy(home_.own.castle());
  const std::vector<IvyPatch> creeps = CastleIvy(moved_.own.castle());
  ASSERT_EQ(creeps.size(), ivy.size());
  for (std::size_t k = 0; k < ivy.size(); ++k) {
    EXPECT_TRUE(Beside(ivy[k].at, creeps[k].at));
    EXPECT_EQ(creeps[k].leaves.size(), ivy[k].leaves.size());
  }
  // The ground leaves the cells of the courts to the castle.
  const world::Land& local = home_.own;
  const Courts courts(local.castle());
  int covered = 0;
  for (const Place middle : {kMiddle, Place{.x = 0.0f, .z = -512.0f}}) {
    const Courts beside(LandAt(local, middle).castle());
    const float half = home_.terrain.half_size();
    for (float x = 1.0f - half; x < half; x += Terrain::kCell) {
      for (float z = 1.0f - half; z < half; z += Terrain::kCell) {
        const bool covers = courts.Cover(x, z);
        covered += covers ? 1 : 0;
        ASSERT_EQ(beside.Cover(x + middle.x, z + middle.z), covers);
      }
    }
  }
  EXPECT_GT(covered, 1000);
  // Moved after it's built, as against built from the plan in the world.
  const auto model = [](const Scene& scene) {
    const castle::Castle& castle = scene.own.castle();
    return ModelOf(castle, Storeys({PlanOf(castle).walk}), scene.look);
  };
  CastleModel home = model(home_);
  Move(home, kMiddle);
  const CastleModel moved = model(moved_);
  ASSERT_EQ(moved.rooms.size(), home.rooms.size());
  for (std::size_t k = 0; k < home.rooms.size(); ++k) {
    EXPECT_LT(Vector3Distance(moved.rooms[k].min, home.rooms[k].min), kClose);
    EXPECT_LT(Vector3Distance(moved.rooms[k].max, home.rooms[k].max), kClose);
  }
  ASSERT_EQ(moved.lamps.size(), home.lamps.size());
  for (std::size_t k = 0; k < home.lamps.size(); ++k) {
    EXPECT_LT(Vector3Distance(moved.lamps[k].at, home.lamps[k].at), kClose);
  }
}

TEST_P(MiddleTest, HasTheSameLandmarks) {
  for (int k = 0; k < home_.own.landmarks_size(); ++k) {
    SCOPED_TRACE(home_.own.landmarks(k).kind_case());
    SameFaces(BuildLandmark(home_.terrain, home_.own.stones(),
                            home_.own.landmarks(k)),
              BuildLandmark(moved_.terrain, moved_.own.stones(),
                            moved_.own.landmarks(k)));
  }
  for (int k = 0; k < home_.own.terminals_size(); ++k) {
    SameFaces(BuildTerminal(home_.terrain, home_.own.terminals(k)),
              BuildTerminal(moved_.terrain, moved_.own.terminals(k)));
  }
  for (int k = 0; k < home_.own.waymarks_size(); ++k) {
    SameFaces(
        BuildWaymark(home_.terrain, home_.own.stones(), home_.own.waymarks(k)),
        BuildWaymark(moved_.terrain, moved_.own.stones(),
                     moved_.own.waymarks(k)));
  }
  for (int k = 0; k < home_.own.plowed_fields_size(); ++k) {
    SameFaces(
        BuildPlowedField(home_.terrain, home_.own.plowed_fields(k)).solid,
        BuildPlowedField(moved_.terrain, moved_.own.plowed_fields(k)).solid);
  }
  const CrossingScene home = RaiseCrossing(home_.terrain, home_.own);
  const CrossingScene moved = RaiseCrossing(moved_.terrain, moved_.own);
  ASSERT_EQ(moved.pieces.size(), home.pieces.size());
  for (std::size_t k = 0; k < home.pieces.size(); ++k) {
    EXPECT_TRUE(Beside(home.pieces[k].at, moved.pieces[k].at));
    SameFaces(home.pieces[k].parts.solid, moved.pieces[k].parts.solid);
  }
  if (home_.own.has_canyons()) {
    const std::vector<CanyonPiece> columns =
        CanyonColumns(home_.terrain, home_.own.canyons());
    const std::vector<CanyonPiece> others =
        CanyonColumns(moved_.terrain, moved_.own.canyons());
    ASSERT_EQ(others.size(), columns.size());
    for (std::size_t k = 0; k < columns.size(); ++k) {
      EXPECT_TRUE(Beside(columns[k].at, others[k].at));
      SameFaces(columns[k].faces, others[k].faces);
    }
  }
}

TEST_P(MiddleTest, HasTheSameFloatingIslands) {
  if (home_.terrain.sky() == nullptr) {
    return;
  }
  const auto build = [](const Scene& scene, int island,
                        std::vector<Vector3>& rim) {
    const SkyIslands& sky = *scene.terrain.sky();
    const world::Land none;
    const Survey survey(sky.ground(), none, kWithoutGates);
    const GroundPaint paint(sky.ground(), scene.look, Biome(), survey);
    const Soil soil(sky.ground(), paint, Paved(none), EarthOf(scene.look));
    Triangles top;
    AddSkyTop(top, sky, island, soil, rim);
    return SkyUnderside(sky, island, rim, scene.look,
                        StonesOf(scene.own.stones()));
  };
  for (int k = 0; k < std::ssize(home_.terrain.sky()->islands()); ++k) {
    std::vector<Vector3> home_rim;
    std::vector<Vector3> moved_rim;
    const std::vector<Face> home = build(home_, k, home_rim);
    const std::vector<Face> moved = build(moved_, k, moved_rim);
    ASSERT_EQ(moved_rim.size(), home_rim.size());
    for (std::size_t r = 0; r < home_rim.size(); ++r) {
      ASSERT_TRUE(Beside(home_rim[r], moved_rim[r]));
    }
    SameFaces(home, moved);
  }
}

INSTANTIATE_TEST_SUITE_P(Lands, MiddleTest, ::testing::Range(0, 5));

}  // namespace
}  // namespace nanommo
