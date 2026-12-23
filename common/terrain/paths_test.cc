#include "common/terrain/paths.h"

#include <cmath>
#include <optional>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace {
nanommo::Terrain Island() {
  return nanommo::Terrain(
      1, nanommo::PlainShape(*nanommo::ReadWorld(NANOMMO_CONTENT)));
}

nanommo::Terrain Land(const char* name) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const int land = nanommo::LandNamed(name);
  return nanommo::Terrain(1 + nanommo::Lands()[land].seed,
                          nanommo::ShapeOf(world, land));
}

void ExpectWalkable(const nanommo::Paths& paths, nanommo::Place from,
                    const std::vector<nanommo::Place>& way) {
  nanommo::Place at = from;
  for (const nanommo::Place& next : way) {
    EXPECT_TRUE(paths.Clear(at, next))
        << "(" << at.x << ", " << at.z << ") to (" << next.x << ", " << next.z
        << ")";
    at = next;
  }
}

}  // namespace

TEST(Paths, WalksStraightWithNothingInTheWay) {
  nanommo::Paths paths{nanommo::Terrain()};
  const std::vector<nanommo::Place> way = paths.Find({-4, -4}, {4, 3});
  ASSERT_EQ(way.size(), 1u);
  EXPECT_EQ(way[0].x, 4.0f);
  EXPECT_EQ(way[0].z, 3.0f);
  EXPECT_EQ(paths.searched(), 0);
}

TEST(Paths, GoesRoundShunnedGroundUnlessItLeadsThere) {
  nanommo::Paths paths{nanommo::Terrain()};
  const std::vector<nanommo::Shunned> shunned = {{.reach = 2.0f}};
  const std::vector<nanommo::Place> round =
      paths.Find({-4, 0}, {4, 0}, nanommo::Paths::Swims::kNo, shunned);
  EXPECT_EQ(paths.Find({-4, 0}, {4, 0}).size(), 1u);
  ASSERT_GT(round.size(), 1u);
  nanommo::Place at{-4, 0};
  for (const nanommo::Place& next : round) {
    EXPECT_TRUE(paths.Clear(at, next, shunned));
    at = next;
  }
  EXPECT_EQ(at.x, 4.0f);

  const std::vector<nanommo::Place> into =
      paths.Find({-4, 0}, {0, 0}, nanommo::Paths::Swims::kNo, shunned);
  ASSERT_FALSE(into.empty());
  EXPECT_EQ(into.back().x, 0.0f);
  const std::vector<nanommo::Place> out =
      paths.Find({0, 0}, {4, 0}, nanommo::Paths::Swims::kNo, shunned);
  ASSERT_FALSE(out.empty());
  EXPECT_EQ(out.back().x, 4.0f);
}

TEST(Paths, GoesNowhereItCantStand) {
  const nanommo::Terrain island = Island();
  nanommo::Paths paths(island);
  EXPECT_TRUE(paths.Find({0, 0}, {250, 250}).empty());
  EXPECT_TRUE(paths.Find({0, 0}, {900, 0}).empty());
}

TEST(Paths, GoesNowhereFarOffTheLand) {
  nanommo::Paths paths{nanommo::Terrain()};
  EXPECT_TRUE(paths.Find({0, 0}, {2.3e18f, 0}).empty());
  EXPECT_TRUE(paths.Find({0, 0}, {0, -3.4e38f}).empty());
  EXPECT_FALSE(paths.Open({std::nanf(""), 0}));
}

TEST(Paths, LeavesAGapTooNarrowForASquare) {
  const nanommo::Terrain town(
      1, nanommo::ShapeOf(*nanommo::ReadWorld(NANOMMO_CONTENT), 0));
  nanommo::Paths paths(town);
  constexpr nanommo::Place kGate{0.0f, 32.0f};
  int gaps = 0;
  int left = 0;
  for (float x = -27.0f; x <= 27.0f; x += 0.3f) {
    for (float z = -27.0f; z <= 27.0f; z += 0.3f) {
      if (!town.Walkable(x, z) || paths.Open({x, z}) ||
          paths.Clear({x, z}, kGate)) {
        continue;
      }
      ++gaps;
      const std::vector<nanommo::Place> way = paths.Find({x, z}, kGate);
      left +=
          !way.empty() && way.back().x == kGate.x && way.back().z == kGate.z;
      for (const nanommo::Place& next : way) {
        ASSERT_TRUE(town.Walkable(next.x, next.z)) << next.x << " " << next.z;
      }
    }
  }
  EXPECT_GT(gaps, 500);
  EXPECT_GT(left, 9 * gaps / 10);
  EXPECT_FALSE(paths.Find({-19.693f, -8.308f}, kGate).empty());
}

TEST(Paths, GoesAroundATree) {
  const nanommo::Terrain island = Island();
  nanommo::Paths paths(island);
  std::optional<nanommo::Tree> found;
  for (const nanommo::Tree& tree : island.trees()) {
    if (paths.Open({tree.x - 2, tree.z}) && paths.Open({tree.x + 2, tree.z}) &&
        paths.Open({tree.x, tree.z - 2}) && paths.Open({tree.x, tree.z + 2})) {
      found = tree;
      break;
    }
  }
  ASSERT_TRUE(found);
  const nanommo::Place from{found->x - 2, found->z};
  const nanommo::Place to{found->x + 2, found->z};
  ASSERT_FALSE(paths.Clear(from, to));

  const std::vector<nanommo::Place> way = paths.Find(from, to);
  ASSERT_GE(way.size(), 2u);
  ExpectWalkable(paths, from, way);
  EXPECT_EQ(way.back().x, to.x);
  EXPECT_EQ(way.back().z, to.z);
  EXPECT_GT(paths.searched(), 0);
}

TEST(Paths, CrossesTheIslandOrGetsAsNearAsItCan) {
  const nanommo::Terrain island = Island();
  nanommo::Paths paths(island);
  for (const nanommo::Place far :
       {nanommo::Place{-150, -150}, nanommo::Place{150, -150},
        nanommo::Place{-150, 150}, nanommo::Place{150, 150}}) {
    nanommo::Place to = far;
    while (!paths.Open(to)) {
      to = {to.x * 0.9f, to.z * 0.9f};
    }
    const std::vector<nanommo::Place> way = paths.Find({0.5f, 0.5f}, to);
    ASSERT_FALSE(way.empty());
    ExpectWalkable(paths, {0.5f, 0.5f}, way);
    EXPECT_EQ(way.back().x, to.x);
    EXPECT_EQ(way.back().z, to.z);
  }
}

TEST(Paths, PutsGroundUnderEveryStep) {
  const nanommo::Terrain island = Island();
  nanommo::Paths paths(island);
  const float edge = island.half_size() * 0.8f;
  int ways = 0;
  for (float from_x = -edge; from_x < edge; from_x += 37.0f) {
    for (float to_z = -edge; to_z < edge; to_z += 41.0f) {
      const nanommo::Place from{from_x, -to_z * 0.7f};
      const nanommo::Place to{-from_x * 0.6f + 13.0f, to_z};
      if (!paths.Open(from) || !island.Walkable(to.x, to.z)) {
        continue;
      }
      const std::vector<nanommo::Place> way = paths.Find(from, to);
      nanommo::Place at = from;
      for (const nanommo::Place& next : way) {
        const float length = std::hypot(next.x - at.x, next.z - at.z);
        for (float walked = 0.05f; walked < length; walked += 0.05f) {
          const float share = walked / length;
          const float x = at.x + (next.x - at.x) * share;
          const float z = at.z + (next.z - at.z) * share;
          ASSERT_TRUE(island.Walkable(x, z))
              << "(" << x << ", " << z << ") on the way from (" << from.x
              << ", " << from.z << ") to (" << to.x << ", " << to.z << ")";
        }
        at = next;
      }
      ways += way.empty() ? 0 : 1;
    }
  }
  EXPECT_GT(ways, 50);
}

TEST(Paths, SwimsWhereItSavesTwoThirdsOfTheWayAndWalksRoundWithout) {
  const nanommo::Terrain island = Land("Meadows");
  nanommo::Paths paths(island);
  const nanommo::Position from{.x = 22.0f, .z = 106.0f};
  const nanommo::Position to{.x = 42.0f, .z = 106.0f};
  const auto wet = [&](nanommo::Paths::Swims swims) {
    float swum = 0.0f;
    float whole = 0.0f;
    nanommo::Position at = from;
    for (const nanommo::Position& next : paths.Route(island, from, to, swims)) {
      const float dx = next.x - at.x;
      const float dz = next.z - at.z;
      const float length = std::hypot(dx, dz);
      const int steps = static_cast<int>(length / 0.25f) + 1;
      for (int step = 0; step < steps; ++step) {
        const float share =
            static_cast<float>(step) / static_cast<float>(steps);
        swum += island.Swims({.x = at.x + dx * share, .z = at.z + dz * share})
                    ? length / static_cast<float>(steps)
                    : 0.0f;
      }
      whole += length;
      at = next;
    }
    EXPECT_NEAR(std::hypot(at.x - to.x, at.z - to.z), 0.0f, 0.5f);
    return std::pair(swum, whole);
  };
  const auto [swum, short_way] = wet(nanommo::Paths::Swims::kYes);
  const auto [dry, long_way] = wet(nanommo::Paths::Swims::kNo);
  EXPECT_GT(swum, 8.0f);
  EXPECT_EQ(dry, 0.0f);
  EXPECT_GT(long_way, short_way + 2.0f * swum);
}

TEST(Paths, DontCrossLavaButLeaveIt) {
  const nanommo::Terrain island = Land("Ashlands");
  nanommo::Paths paths(island);
  const nanommo::Position shore{.x = 6.0f, .z = 149.0f};
  const nanommo::Position lava{.x = 6.0f, .z = 162.0f};
  ASSERT_TRUE(island.Swims(lava));
  EXPECT_TRUE(
      paths.Route(island, shore, lava, nanommo::Paths::Swims::kYes).empty());
  const std::vector<nanommo::Position> out =
      paths.Route(island, lava, shore, nanommo::Paths::Swims::kYes);
  ASSERT_FALSE(out.empty());
  EXPECT_TRUE(island.Walkable(out.back()));
}

TEST(Paths, GoUpACastlesStairsFromTheLandAroundItAndDownAgain) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const int land = nanommo::LandNamed("Candlemere");
  const nanommo::Terrain castle(1 + nanommo::Lands()[land].seed,
                                nanommo::ShapeOf(world, land));
  nanommo::Paths paths(castle);
  const nanommo::Storeys::Bounds in = castle.storeys()->BoundsOf(3);
  std::optional<nanommo::Position> up;
  for (float x = in.x0; x < in.x1 && !up; x += 1.0f) {
    const nanommo::Position at{
        .x = x, .z = (in.z0 + in.z1) / 2.0f, .storey = 3};
    up = castle.Walkable(at) ? std::optional(at) : std::nullopt;
  }
  ASSERT_TRUE(up);
  const nanommo::Position gate{.x = 0.0f, .z = 10.0f};
  for (const auto& [from, to] : {std::pair{gate, *up}, std::pair{*up, gate}}) {
    const std::vector<nanommo::Position> way = paths.Route(castle, from, to);
    ASSERT_FALSE(way.empty());
    EXPECT_EQ(way.back(), to);
    nanommo::Position at = from;
    for (const nanommo::Position next : way) {
      EXPECT_TRUE(paths.Straight(castle, at, next));
      at = next;
    }
  }
  const nanommo::Position over{.x = up->x, .z = up->z, .storey = 14};
  EXPECT_TRUE(paths.Route(castle, gate, over).empty());
}
