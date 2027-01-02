#include "common/terrain/ground.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/continent.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"
#include "common/terrain/tiles.h"

namespace nanommo {
namespace {

constexpr float kNorthSeam = -256.0f;
constexpr float kSouthSeam = 256.0f;

const world::World& World() {
  static const world::World world = *ReadWorld(NANOMMO_CONTENT);
  return world;
}

const Terrain& Meadows() {
  static const Terrain meadows(1, ShapeOf(World(), LandNamed("Meadows")));
  return meadows;
}

class JoinedGroundTest : public ::testing::TestWithParam<uint32_t> {
 protected:
  static const std::vector<Terrain>& Tiles() {
    static std::map<uint32_t, std::vector<Terrain>> made;
    std::vector<Terrain>& tiles = made[GetParam()];
    if (tiles.empty()) {
      tiles = JoinedTerrainsOf(World(), GetParam());
    }
    return tiles;
  }

  /// Where a road goes over a seam.
  static Place OnTheRoad(float seam) {
    const std::vector<Place>& road =
        Tiles()[1].shape().join.roads[seam < 0.0f ? 0 : 1].through;
    return *std::ranges::min_element(
        road, {}, [seam](const Place& at) { return std::abs(at.z - seam); });
  }

  WorldGround ground_{std::span<const Terrain>(Tiles())};
};

TEST(WorldGround, FindsTheClosestPlaceBesideWhatIsInTheWay) {
  const Terrain& meadows = Meadows();
  const WorldGround ground = meadows;
  int blocked = 0;
  for (const Tree& tree : meadows.trees()) {
    const Position at{.x = tree.x, .z = tree.z};
    if (meadows.Walkable(at)) {
      continue;
    }
    ++blocked;
    EXPECT_FALSE(ground.WalkableBy(at, 0.0f));
    const std::optional<Position> beside = ground.WalkableBy(at, 8.0f);
    ASSERT_TRUE(beside) << tree.x << ", " << tree.z;
    EXPECT_TRUE(meadows.Walkable(*beside));
    EXPECT_LE(DistanceBetween(at, *beside), 8.0f);
  }
  EXPECT_GT(blocked, 0);
}

TEST(WorldGround, AnswersWithTheTerrainOfALandOnItsOwn) {
  const WorldGround ground = Meadows();
  EXPECT_FALSE(ground.joined());
  EXPECT_EQ(&ground.At(0.0f, 0.0f), &Meadows());
  EXPECT_EQ(&ground.At(900.0f, -900.0f), &Meadows());
  EXPECT_EQ(&ground.Of(LandNamed("Ashlands")), &Meadows());
  EXPECT_EQ(ground.reach_x(), Meadows().edge());
  EXPECT_EQ(ground.reach_z(), Meadows().edge());
  EXPECT_EQ(ground.CeilingAt(0.0f, -250.0f), Meadows().shape().flight.ceiling);
  const Position far = ground.Inside(400.0f, -400.0f);
  EXPECT_EQ(far.x, Coordinate(Meadows().edge()));
  EXPECT_EQ(far.z, Coordinate(-Meadows().edge()));
}

TEST_P(JoinedGroundTest, HasATileForEachPlace) {
  EXPECT_TRUE(ground_.joined());
  EXPECT_EQ(ground_.At(20.0f, -700.0f).shape().join.land,
            LandNamed("Candlemere"));
  EXPECT_EQ(ground_.At(20.0f, kNorthSeam - 0.001f).shape().join.land,
            LandNamed("Candlemere"));
  EXPECT_EQ(ground_.At(20.0f, kNorthSeam).shape().join.land,
            LandNamed("Meadows"));
  EXPECT_EQ(ground_.At(20.0f, kSouthSeam).shape().join.land,
            LandNamed("Ashlands"));
  for (const char* land : {"Candlemere", "Meadows", "Ashlands"}) {
    EXPECT_EQ(ground_.Of(LandNamed(land)).shape().join.land, LandNamed(land));
  }
}

TEST_P(JoinedGroundTest, KeepsBodiesOffTheOuterEdgesAlone) {
  const Position north = ground_.Inside(-400.0f, -1000.0f);
  EXPECT_EQ(north.x, Coordinate(-255.5f));
  EXPECT_EQ(north.z, Coordinate(-767.5f));
  const Position south = ground_.Inside(400.0f, 1000.0f);
  EXPECT_EQ(south.x, Coordinate(255.5f));
  EXPECT_EQ(south.z, Coordinate(767.5f));
  for (const float seam : {kNorthSeam, kSouthSeam}) {
    for (float off = -0.6f; off <= 0.6f; off += 0.1f) {
      const Place at{.x = OnTheRoad(seam).x, .z = seam + off};
      EXPECT_EQ(ground_.Inside(at.x, at.z).z, Coordinate(at.z));
      EXPECT_TRUE(ground_.At(at.x, at.z).Walkable(at.x, at.z)) << at.z;
    }
  }
  EXPECT_FALSE(ground_.At(0.0f, 767.8f)
                   .Passable(0.0f, 767.8f, Terrain::kAnyDepth, 0.0f));
}

TEST_P(JoinedGroundTest, BringsTheCeilingFromOneLandToTheNext) {
  const float meadows = Meadows().shape().flight.ceiling;
  const float ashlands = ShapeOf(World(), LandNamed("Ashlands")).flight.ceiling;
  EXPECT_FLOAT_EQ(ground_.CeilingAt(0.0f, 0.0f), meadows);
  EXPECT_FLOAT_EQ(ground_.CeilingAt(0.0f, 500.0f), ashlands);
  EXPECT_FLOAT_EQ(ground_.CeilingAt(0.0f, kSouthSeam),
                  (meadows + ashlands) / 2.0f);
  for (float z = -700.0f; z <= 0.0f; z += 0.25f) {
    EXPECT_FLOAT_EQ(ground_.CeilingAt(0.0f, z), meadows) << z;
  }
}

TEST_P(JoinedGroundTest, SinksTheCeilingToTheSeaOnTheWayToALandWithoutOne) {
  world::World world = World();
  world.mutable_lands(LandNamed("Candlemere"))->clear_ceiling();
  const std::vector<Terrain> tiles = JoinedTerrainsOf(world, GetParam());
  const WorldGround ground{std::span<const Terrain>(tiles)};
  const float meadows = Meadows().shape().flight.ceiling;
  EXPECT_FLOAT_EQ(ground.CeilingAt(0.0f, 0.0f), meadows);
  EXPECT_FLOAT_EQ(ground.CeilingAt(0.0f, kNorthSeam), 0.0f);
  EXPECT_LT(ground.CeilingAt(0.0f, kNorthSeam - 10.0f), -1.0f);
  EXPECT_LT(ground.CeilingAt(0.0f, -512.0f), -1.0f);
  const float most = 0.25f * 1.6f * 2.0f * meadows / kBlendBand;
  float before = ground.CeilingAt(0.0f, -700.0f);
  for (float z = -700.0f; z <= 700.0f; z += 0.25f) {
    const float ceiling = ground.CeilingAt(0.0f, z);
    EXPECT_LT(std::abs(ceiling - before), most) << z;
    before = ceiling;
  }
}

TEST_P(JoinedGroundTest, OpensTheAirOverTheDyke) {
  const Terrain& meadows = ground_.Of(LandNamed("Meadows"));
  int rocks = 0;
  for (float x = -240.0f; x <= 240.0f; x += 4.0f) {
    const Place at{.x = x, .z = kSouthSeam - 2.0f};
    if (!meadows.OnADyke(at.x, at.z)) {
      continue;
    }
    const float top = meadows.Height(at.x, at.z);
    EXPECT_FALSE(meadows.Walkable(at.x, at.z));
    EXPECT_FALSE(meadows.RoomAt(0, at.x, at.z, top - 1.0f));
    const std::optional<Room> room = meadows.RoomAt(0, at.x, at.z, top + 5.0f);
    ASSERT_TRUE(room) << x;
    EXPECT_NEAR(room->under, top, 0.2f);
    EXPECT_FALSE(room->carries);
    EXPECT_EQ(room->off_z, -1.0f);
    ++rocks;
  }
  EXPECT_GT(rocks, 40);
}

TEST_P(JoinedGroundTest, HasNoTreeOrBoulderOverASeam) {
  for (const Terrain& tile : ground_.tiles()) {
    EXPECT_FALSE(tile.trees().empty());
    for (const float seam : {kNorthSeam, kSouthSeam}) {
      for (const Tree& tree : tile.trees()) {
        EXPECT_GT(std::abs(tree.z - seam), Terrain::TrunkReach(tree)) << tree.x;
      }
      for (const Rock& rock : tile.rocks()) {
        EXPECT_TRUE(rock.size < 1.0f ||
                    std::abs(rock.z - seam) > 0.45f * rock.size)
            << rock.x;
      }
    }
  }
}

TEST_P(JoinedGroundTest, MeetsOverASeam) {
  for (const float seam : {kNorthSeam, kSouthSeam}) {
    const float x = OnTheRoad(seam).x;
    const Position north{.x = x, .z = seam - 0.8f};
    const Position south{.x = x, .z = seam + 0.8f};
    EXPECT_TRUE(ground_.Meets(north, south));
    EXPECT_TRUE(ground_.Meets(south, north));
    EXPECT_FALSE(ground_.Meets(north, {.x = x, .z = south.z, .height = 6.0f}));
  }
}

TEST_P(JoinedGroundTest, HasPathsOverItsSeams) {
  Paths paths(ground_);
  for (const float seam : {kNorthSeam, kSouthSeam}) {
    const float x = OnTheRoad(seam).x;
    const Place from{.x = x, .z = seam - 12.0f};
    const Place to{.x = x, .z = seam + 12.0f};
    const std::vector<Place> way = paths.Find(from, to);
    ASSERT_FALSE(way.empty()) << seam;
    EXPECT_EQ(way.back().z, to.z);
    EXPECT_EQ(paths.Find(to, from).back().z, from.z);
  }
}

TEST_P(JoinedGroundTest, HasRoutesFromEachLandToTheOthers) {
  Paths paths(ground_);
  const std::vector<Position> middles = {
      {.z = -512.0f}, {.z = 0.0f}, {.z = 512.0f}};
  for (const Position from : middles) {
    for (const Position to : middles) {
      if (from == to) {
        continue;
      }
      SCOPED_TRACE(::testing::Message() << from.z << " to " << to.z);
      const std::vector<Position> way =
          paths.Route(ground_, from, to, Paths::Swims::kYes);
      ASSERT_FALSE(way.empty());
      EXPECT_EQ(way.back(), to);
      float length = 0.0f;
      Position at = from;
      for (const Position next : way) {
        length += std::hypot(next.x - at.x, next.z - at.z);
        at = next;
      }
      EXPECT_LT(length, 1.25f * std::abs(to.z - from.z));
    }
  }
}

TEST_P(JoinedGroundTest, SwimsOverTheNorthernSeamAndNotOverTheDyke) {
  Paths paths(ground_);
  for (const float x : {-150.0f, 150.0f}) {
    const Position from{.x = x, .z = kNorthSeam - 10.0f};
    const Position to{.x = x, .z = kNorthSeam + 10.0f};
    ASSERT_TRUE(ground_.At(from).Swims(from));
    ASSERT_TRUE(ground_.At(to).Swims(to));
    const std::vector<Position> way =
        paths.Route(ground_, from, to, Paths::Swims::kYes);
    ASSERT_EQ(way.size(), 1u);
    EXPECT_EQ(way.back(), to);
    EXPECT_FALSE(paths.Wet({.x = x, .z = kSouthSeam}));
    EXPECT_FALSE(paths.Open({.x = x, .z = kSouthSeam}));
  }
}

INSTANTIATE_TEST_SUITE_P(Seeds, JoinedGroundTest, ::testing::Values(1u, 2u));

}  // namespace
}  // namespace nanommo
