#include "common/terrain/paths.h"

#include <cmath>
#include <optional>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/ground.h"
#include "common/terrain/lands.h"
#include "common/terrain/storey_paths.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace {
nanommo::Terrain Island() {
  return nanommo::Terrain(
      1, nanommo::PlainShape(*nanommo::ReadWorld(NANOMMO_CONTENT)));
}

// A river along z at x of 60 between two level banks.
nanommo::IslandShape River() {
  nanommo::IslandShape shape =
      nanommo::PlainShape(*nanommo::ReadWorld(NANOMMO_CONTENT));
  shape.channels = {{.narrowest = 5.0f,
                     .widest = 5.0f,
                     .banks = 4.0f,
                     .route = {{60.0f, -250.0f}, {60.0f, 250.0f}}}};
  for (const float x : {46.0f, 74.0f}) {
    shape.pads.push_back({.x = x,
                          .z = 0.0f,
                          .radius = 6.0f,
                          .height = 2.0f,
                          .fade = 4.0f,
                          .open = 8.0f});
  }
  return shape;
}

nanommo::StoreyPlan Deck() {
  nanommo::StoreyPlan plan;
  plan.floors.push_back({.storey = 1,
                         .x0 = 48.0f,
                         .z0 = -1.5f,
                         .x1 = 72.0f,
                         .z1 = -1.5f,
                         .rise = nanommo::Floor::Rise::kAlong,
                         .outline = {{48.0f, -1.5f},
                                     {72.0f, -1.5f},
                                     {72.0f, 1.5f},
                                     {48.0f, 1.5f}},
                         .profile = {2.0f, 4.0f, 4.0f, 2.0f}});
  for (const float x : {48.0f, 66.0f}) {
    plan.floors.push_back(
        {.x0 = x, .z0 = -1.5f, .x1 = x + 6.0f, .z1 = 1.5f, .hole = true});
  }
  for (const float z : {-1.5f, 1.5f}) {
    plan.solids.push_back({.x = 60.0f,
                           .z = z,
                           .half_x = 12.0f,
                           .half_z = 0.05f,
                           .low = 2.0f,
                           .high = 5.0f,
                           .open = true});
  }
  plan.ways_in = {{46.5f, 0.5f}, {73.5f, 0.5f}};
  return plan;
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
  constexpr nanommo::Place kGate{0.0f, 43.0f};
  int gaps = 0;
  int left = 0;
  for (float x = -35.0f; x <= 35.0f; x += 0.4f) {
    for (float z = -35.0f; z <= 35.0f; z += 0.4f) {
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
}

TEST(Paths, EndsInAGapTooNarrowForASquare) {
  const nanommo::Terrain town(
      1, nanommo::ShapeOf(*nanommo::ReadWorld(NANOMMO_CONTENT), 0));
  const nanommo::WorldGround ground(town);
  nanommo::Paths paths(ground);
  const nanommo::Position gate{.x = 0.0f, .z = 43.0f};
  int gaps = 0;
  int reached = 0;
  for (int i = -87; i <= 87; ++i) {
    for (int j = -87; j <= 87; ++j) {
      const nanommo::Position to{.x = 0.4f * static_cast<float>(i),
                                 .z = 0.4f * static_cast<float>(j)};
      if (!town.Walkable(to) || paths.Open(nanommo::PlaceOf(to))) {
        continue;
      }
      ++gaps;
      const std::vector<nanommo::Position> way = paths.Route(ground, gate, to);
      reached += !way.empty() && way.back() == to;
      for (const nanommo::Position& next : way) {
        ASSERT_TRUE(town.Walkable(next)) << next.x << " " << next.z;
      }
    }
  }
  EXPECT_GT(gaps, 500);
  EXPECT_GT(reached, 9 * gaps / 10);
}

TEST(Paths, GoesStraightToAGapItCanWalkInto) {
  const nanommo::Terrain town(
      1, nanommo::ShapeOf(*nanommo::ReadWorld(NANOMMO_CONTENT), 0));
  const nanommo::WorldGround ground(town);
  nanommo::Paths paths(ground);
  int straight = 0;
  for (int i = -87; i <= 87; ++i) {
    for (int j = -87; j <= 87; ++j) {
      const nanommo::Position gap{.x = 0.4f * static_cast<float>(i),
                                  .z = 0.4f * static_cast<float>(j)};
      const nanommo::Position by{.x = gap.x + 3.0f, .z = gap.z};
      if (paths.Open(nanommo::PlaceOf(gap)) ||
          !nanommo::StraightWalk(ground, by, gap) ||
          !nanommo::StraightWalk(ground, gap, by)) {
        continue;
      }
      ++straight;
      EXPECT_EQ(paths.Route(ground, by, gap), std::vector{gap});
      EXPECT_EQ(paths.Route(ground, gap, by), std::vector{by});
    }
  }
  EXPECT_GT(straight, 100);
}

TEST(Paths, GoesNowhereInsideATree) {
  const nanommo::Terrain island = Island();
  const nanommo::WorldGround ground(island);
  nanommo::Paths paths(ground);
  for (const nanommo::Tree& tree : island.trees()) {
    EXPECT_TRUE(paths.Route(ground, {}, {.x = tree.x, .z = tree.z}).empty());
  }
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
  const nanommo::Storeys::Bounds in = castle.castle()->BoundsOf(3);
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

TEST(Paths, CrossARiverOverADeck) {
  nanommo::IslandShape shape = River();
  const nanommo::Terrain bare(1, shape);
  shape.storeys = {Deck()};
  const nanommo::Terrain river(1, shape);
  nanommo::Paths without(bare);
  nanommo::Paths paths(river);
  const nanommo::Position west{.x = 20.0f, .z = 8.0f};
  const nanommo::Position east{.x = 90.0f, .z = -14.0f};
  ASSERT_TRUE(paths.Stands(river, west));
  ASSERT_TRUE(paths.Stands(river, east));
  const std::vector<nanommo::Position> short_of =
      without.Route(bare, west, east);
  ASSERT_FALSE(short_of.empty());
  EXPECT_LT(short_of.back().x.metres(), 60.0f);
  for (const auto& [from, to] :
       {std::pair{west, east}, std::pair{east, west}}) {
    const std::vector<nanommo::Position> way = paths.Route(river, from, to);
    ASSERT_FALSE(way.empty());
    EXPECT_EQ(way.back(), to);
    nanommo::Position at = from;
    bool over = false;
    for (const nanommo::Position next : way) {
      EXPECT_TRUE(nanommo::StraightWalk(river, at, next))
          << at.x.metres() << ", " << at.z.metres() << " to " << next.x.metres()
          << ", " << next.z.metres();
      over = over || (at.x < nanommo::Coordinate(60.0f)) !=
                         (next.x < nanommo::Coordinate(60.0f));
      at = next;
    }
    EXPECT_TRUE(over);
  }
}

TEST(Paths, EndAndStartOnADeck) {
  nanommo::IslandShape shape = River();
  shape.storeys = {Deck()};
  const nanommo::Terrain river(1, shape);
  nanommo::Paths paths(river);
  const nanommo::Position middle{.x = 60.0f, .z = 0.0f, .storey = 1};
  for (const nanommo::Position bank :
       {nanommo::Position{.x = 20.0f, .z = 8.0f},
        nanommo::Position{.x = 90.0f, .z = -14.0f}}) {
    for (const auto& [from, to] :
         {std::pair{bank, middle}, std::pair{middle, bank}}) {
      const std::vector<nanommo::Position> way = paths.Route(river, from, to);
      ASSERT_FALSE(way.empty());
      EXPECT_EQ(way.back(), to);
      EXPECT_LT(way.size(), 12u);
    }
  }
}

TEST(Paths, FarFromADeckAreThoseOfTheLandWithoutIt) {
  nanommo::IslandShape shape = River();
  const nanommo::Terrain bare(1, shape);
  shape.storeys = {Deck()};
  const nanommo::Terrain river(1, shape);
  nanommo::Paths without(bare);
  nanommo::Paths paths(river);
  int ways = 0;
  for (float z = -120.0f; z < 120.0f; z += 11.0f) {
    const nanommo::Position from{.x = 15.0f, .z = z};
    const nanommo::Position to{.x = -40.0f, .z = -0.8f * z};
    const std::vector<nanommo::Position> way = paths.Route(river, from, to);
    EXPECT_EQ(way, without.Route(bare, from, to));
    EXPECT_EQ(paths.searched(), without.searched());
    ways += way.empty() ? 0 : 1;
  }
  EXPECT_GT(ways, 10);
}
