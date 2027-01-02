#include "common/content/sky_islands.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/noise.h"
#include "common/terrain/sky_islands.h"
#include "common/terrain/terrain.h"

namespace {

std::string Refusal(
    const std::function<void(nanommo::world::SkyIsland&)>& change) {
  nanommo::world::Land land;
  land.set_name("Meadows");
  nanommo::world::SkyIsland& island = *land.add_sky_islands();
  island.set_x(40.0f);
  island.set_z(-20.0f);
  island.set_height(70.0f);
  island.set_across(40.0f);
  island.set_deep(25.0f);
  change(island);
  return std::string(nanommo::CheckSkyIslands(land).message());
}

}  // namespace

TEST(SkyIslandContent, HangsSixOverTheMeadows) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain meadows(1, nanommo::ShapeOf(world, 0));
  ASSERT_NE(meadows.sky(), nullptr);
  const nanommo::SkyIslands& sky = *meadows.sky();
  EXPECT_EQ(sky.islands().size(), 6u);
  int streams = 0;
  for (const nanommo::SkyIsland& island : sky.islands()) {
    EXPECT_GT(island.height - island.deep,
              meadows.Height(island.x, island.z) + 15.0f);
    streams += static_cast<int>(island.falls.size());
  }
  EXPECT_EQ(std::ssize(sky.streams()), streams);
  EXPECT_EQ(nanommo::Terrain(1, nanommo::ShapeOf(world, 1)).sky(), nullptr);
}

TEST(SkyIslandContent, DigsALevelBasinUnderEachFallOverDryGround) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain meadows(1, nanommo::ShapeOf(world, 0));
  const std::vector<nanommo::SkyStream>& streams = meadows.sky()->streams();
  ASSERT_GE(meadows.basins().size(), 3u);
  for (const nanommo::Basin& basin : meadows.basins()) {
    SCOPED_TRACE(basin.stream);
    EXPECT_EQ(basin.x, streams[basin.stream].foot.x);
    EXPECT_EQ(basin.z, streams[basin.stream].foot.z);
    EXPECT_GT(basin.level, nanommo::Terrain::kSeaLevel);
    EXPECT_LE(meadows.Height(basin.x, basin.z), basin.level);
    for (int k = 0; k < 32; ++k) {
      const float turn = static_cast<float>(k) / 32.0f;
      const float x =
          basin.x + basin.radius * nanommo::SineOfTurn(turn + 0.25f);
      const float z = basin.z + basin.radius * nanommo::SineOfTurn(turn);
      EXPECT_GT(meadows.Height(x, z), basin.level - 0.31f) << turn;
      EXPECT_LT(meadows.Height(x, z), basin.level + 0.8f) << turn;
    }
    for (const nanommo::Tree& tree : meadows.trees()) {
      EXPECT_GT(std::hypot(tree.x - basin.x, tree.z - basin.z), basin.radius);
    }
    for (const nanommo::Rock& rock : meadows.rocks()) {
      EXPECT_GT(std::hypot(rock.x - basin.x, rock.z - basin.z), basin.radius);
    }
  }
}

TEST(SkyIslandContent, LeavesTheLandAwayFromTheFallsAsItWas) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::IslandShape shape = nanommo::ShapeOf(world, 0);
  nanommo::IslandShape without = shape;
  without.sky_islands.clear();
  const nanommo::Terrain meadows(1, shape);
  const nanommo::Terrain bare(1, without);
  ASSERT_TRUE(bare.basins().empty());
  for (int j = 0; j <= meadows.cells(); ++j) {
    for (int i = 0; i <= meadows.cells(); ++i) {
      const nanommo::Place at = meadows.CornerAt(i, j);
      const bool near_a_basin = std::ranges::any_of(
          meadows.basins(), [&at](const nanommo::Basin& basin) {
            return std::hypot(at.x - basin.x, at.z - basin.z) <
                   basin.radius + 24.0f;
          });
      if (!near_a_basin) {
        ASSERT_EQ(meadows.Corner(i, j), bare.Corner(i, j))
            << at.x << ", " << at.z;
      }
    }
  }
}

TEST(SkyIslandContent, TakesAnIslandOfUsualNumbers) {
  EXPECT_EQ(Refusal([](auto& /*island*/) {}), "");
}

TEST(SkyIslandContent, RefusesSizesThatDontAddUp) {
  EXPECT_EQ(Refusal([](auto& island) { island.clear_deep(); }),
            "Meadows has a sky island at 40, -20, which needs an across and a "
            "deep above 0");
  EXPECT_EQ(Refusal([](auto& island) { island.set_wide(1.5f); }),
            "Meadows has a sky island at 40, -20 with a wide of 1.5, which is "
            "a share of the length above 0 and up to 1");
  EXPECT_EQ(Refusal([](auto& island) { island.set_ragged(1.0f); }),
            "Meadows has a sky island at 40, -20 with a ragged of 1, which is "
            "a share below 1");
  EXPECT_EQ(Refusal([](auto& island) { island.set_trees(1.2f); }),
            "Meadows has a sky island at 40, -20 with trees or rocks above 1, "
            "which are shares");
  EXPECT_EQ(Refusal([](auto& island) { island.set_open(36.0f); }),
            "Meadows has a sky island at 40, -20, whose level circle of 36 m "
            "comes too close to the edge");
}

TEST(SkyIslandContent, RefusesAnIslandTooLowOrPastTheEdgeOfTheLand) {
  EXPECT_EQ(Refusal([](auto& island) { island.set_height(45.0f); }),
            "Meadows has a sky island at 40, -20, whose tip is 20 m over the "
            "sea, which needs to be 24 or more");
  EXPECT_EQ(Refusal([](auto& island) { island.set_x(230.0f); }),
            "Meadows has a sky island at 230, -20, which reaches past the edge "
            "of the land");
}

TEST(SkyIslandContent, RefusesAFallTooNarrowOrTooWideForItsIsland) {
  EXPECT_EQ(Refusal([](auto& island) { island.add_falls()->set_width(1.0f); }),
            "Meadows has a sky island at 40, -20 with a fall 1 m wide, which "
            "needs to be 2.5 or more");
  EXPECT_EQ(Refusal([](auto& island) { island.add_falls()->set_width(9.0f); }),
            "Meadows has a sky island at 40, -20, which is too small for a "
            "fall 9 m wide");
}

TEST(SkyIslandContent, KeepsAnIslandClearOfTheSeaAtItsLowest) {
  const auto high = [](float bob) {
    return Refusal([bob](auto& island) {
      island.set_height(island.deep() + 26.0f);
      island.set_bob(bob);
    });
  };
  EXPECT_EQ(high(1.5f), "");
  EXPECT_EQ(high(3.0f),
            "Meadows has a sky island at 40, -20, whose tip is 23 m over the "
            "sea, which needs to be 24 or more");
}

TEST(SkyIslandContent, RefusesAnIslandOverACastle) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const auto land = std::ranges::find_if(world.lands(), [](const auto& each) {
    return each.has_castle() && !each.castle().buried();
  });
  ASSERT_NE(land, world.lands().end());
  const auto refusal = [&land](float x) {
    nanommo::world::Land own = *land;
    own.set_name("Meadows");
    own.clear_sky_islands();
    nanommo::world::SkyIsland& island = *own.add_sky_islands();
    island.set_x(x);
    island.set_z(land->castle().z());
    island.set_height(90.0f);
    island.set_across(30.0f);
    island.set_deep(20.0f);
    return std::string(nanommo::CheckSkyIslands(own).message());
  };
  EXPECT_EQ(refusal(0.0f),
            "Meadows has a sky island at 0, -138, which hangs over the castle, "
            "whose storeys it shares");
  EXPECT_EQ(refusal(200.0f), "");
}

TEST(SkyIslandContent, RefusesIslandsOverEachOther) {
  nanommo::world::Land land;
  land.set_name("Meadows");
  for (const float x : {0.0f, 30.0f}) {
    nanommo::world::SkyIsland& island = *land.add_sky_islands();
    island.set_x(x);
    island.set_height(70.0f + x);
    island.set_across(28.0f);
    island.set_deep(20.0f);
  }
  EXPECT_EQ(nanommo::CheckSkyIslands(land).message(),
            "Meadows has a sky island at 30, 0, which can reach over or under "
            "the one at 0, 0");
}
