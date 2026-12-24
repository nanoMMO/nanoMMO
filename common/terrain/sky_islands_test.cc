#include "common/terrain/sky_islands.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace {

nanommo::IslandShape Shape() {
  nanommo::IslandShape shape;
  shape.wild = {3, 1};
  shape.trees.size = {.smallest = 0.8f, .spread = 0.6f};
  shape.sky_islands = {{.x = -40.0f,
                        .z = 30.0f,
                        .height = 70.0f,
                        .across = 60.0f,
                        .wide = 0.7f,
                        .facing = 0.2f,
                        .deep = 30.0f,
                        .ragged = 0.25f,
                        .hills = 4.0f,
                        .open = 16.0f,
                        .trees = 0.4f,
                        .rocks = 0.3f,
                        .seed = 3,
                        .falls = {{.facing = 0.25f, .width = 4.0f}}},
                       {.x = 40.0f,
                        .z = 30.0f,
                        .height = 100.0f,
                        .across = 24.0f,
                        .deep = 18.0f,
                        .seed = 9}};
  return shape;
}

bool IsOverALowStone(const nanommo::SkyIslands& sky, float x, float z) {
  const nanommo::Terrain& ground = sky.ground();
  for (int r = 0; r < std::ssize(ground.rocks()); ++r) {
    const nanommo::Rock& rock = ground.rocks()[r];
    if (std::hypot(x - rock.x, z - rock.z) <
        nanommo::Terrain::RockReach(rock)) {
      return ground.RockTopAt(r).height <=
             ground.Height(x, z) + nanommo::Storeys::kKnee;
    }
  }
  return false;
}

}  // namespace

TEST(SkyIslands, AreTheSameOnEveryMachine) {
  const nanommo::SkyIslands sky(Shape());
  uint32_t hash = 2166136261u;
  const auto add = [&hash](float value) {
    hash ^= std::bit_cast<uint32_t>(value);
    hash *= 16777619u;
  };
  const nanommo::Terrain& ground = sky.ground();
  for (int j = 0; j <= ground.cells(); ++j) {
    for (int i = 0; i <= ground.cells(); ++i) {
      add(ground.Corner(i, j));
      add(ground.OutAt(i, j));
    }
  }
  for (const nanommo::Tree& tree : ground.trees()) {
    add(tree.x);
    add(tree.z);
  }
  for (const nanommo::Rock& rock : ground.rocks()) {
    add(rock.x);
    add(rock.size);
  }
  add(*sky.Underside(-40.0f, 30.0f));
  EXPECT_EQ(hash, 2873039624u);
}

TEST(SkyIslands, HaveGroundInsideTheirEdgesAlone) {
  const nanommo::SkyIslands sky(Shape());

  EXPECT_EQ(sky.At(-40.0f, 30.0f), 0);
  EXPECT_EQ(sky.At(40.0f, 30.0f), 1);
  EXPECT_EQ(sky.At(0.0f, 30.0f), -1);
  EXPECT_EQ(sky.Top(0.0f, 30.0f), std::nullopt);
  EXPECT_EQ(sky.Underside(0.0f, 30.0f), std::nullopt);
  EXPECT_FALSE(sky.Walkable(0.0f, 30.0f));
  EXPECT_FALSE(sky.Walkable(-400.0f, 30.0f));
  EXPECT_TRUE(sky.Walkable(-40.0f, 30.0f));
}

TEST(SkyIslands, StandAtTheirHeightWithTheRockBelow) {
  const nanommo::SkyIslands sky(Shape());
  const nanommo::Place tip = sky.spurs(0).front().at;
  EXPECT_NEAR(*sky.Underside(tip.x, tip.z), 40.0f, 1.0f);

  int ground = 0;
  for (float z = -10.0f; z <= 70.0f; z += 1.3f) {
    for (float x = -80.0f; x <= 60.0f; x += 1.3f) {
      const int island = sky.At(x, z);
      if (island < 0) {
        continue;
      }
      ++ground;
      const float height = sky.islands()[island].height;
      EXPECT_NEAR(*sky.Top(x, z), height, 5.0f);
      EXPECT_LT(*sky.Underside(x, z), *sky.Top(x, z) - 0.5f);
      EXPECT_GE(*sky.Underside(x, z), height - sky.islands()[island].deep);
    }
  }
  EXPECT_GT(ground, 900);
}

TEST(SkyIslands, DriftInOneCopyOfTheTerrainAlone) {
  const nanommo::Terrain still(1, Shape());
  nanommo::Terrain moving = still;
  for (const float lift : {-3.0f, 2.0f}) {
    moving.set_drift({lift, 0.0f});
    const nanommo::Terrain copy = moving;
    const float top = still.HeightUnder(-40.0f, 71.0f, 30.0f);
    EXPECT_NEAR(top, 70.0f, 0.1f);
    EXPECT_FLOAT_EQ(copy.HeightUnder(-40.0f, top + lift, 30.0f), top + lift);
    EXPECT_FLOAT_EQ(copy.Top(-40.0f, 30.0f, top), top + lift);
    EXPECT_EQ(copy.Under(-40.0f, top + lift, 30.0f).storey,
              nanommo::SkyIslands::kStorey);
    EXPECT_FLOAT_EQ(copy.HeightUnder(-40.0f, 20.0f, 30.0f),
                    still.Height(-40.0f, 30.0f));
    EXPECT_FLOAT_EQ(copy.HeightUnder(40.0f, 101.0f, 30.0f),
                    still.HeightUnder(40.0f, 101.0f, 30.0f));
  }
}

TEST(SkyIslands, LeaveTheirMiddleLevelAndOpen) {
  const nanommo::SkyIslands sky(Shape());
  for (float turn = 0.0f; turn < 6.28f; turn += 0.2f) {
    const float x = -40.0f + 6.0f * std::cos(turn);
    const float z = 30.0f + 6.0f * std::sin(turn);
    EXPECT_NEAR(*sky.Top(x, z), 70.0f, 0.05f);
    EXPECT_TRUE(sky.Walkable(x, z));
  }
}

TEST(SkyIslands, RunAStreamFromASpringToTheEdge) {
  const nanommo::SkyIslands sky(Shape());
  ASSERT_EQ(sky.streams().size(), 1u);
  const nanommo::SkyStream& stream = sky.streams()[0];

  EXPECT_NEAR(sky.Out(0, stream.lip.x, stream.lip.z), 0.0f, 0.01f);
  EXPECT_GT(stream.lip.x, -40.0f);
  EXPECT_NEAR(stream.lip.z, 30.0f, 0.01f);
  for (std::size_t k = 0; k + 1 < stream.route.size(); ++k) {
    const nanommo::Place& at = stream.route[k];
    if (sky.At(at.x, at.z) == 0) {
      EXPECT_LT(*sky.Top(at.x, at.z), stream.level - 0.2f);
    }
  }
  for (const nanommo::Tree& tree : sky.ground().trees()) {
    EXPECT_GT(nanommo::FromRoute(stream.route, tree.x, tree.z).first, 2.0f);
  }
}

TEST(SkyIslands, StopPlayersAtTheirTrunksAndBoulders) {
  const nanommo::SkyIslands sky(Shape());
  const nanommo::Terrain& ground = sky.ground();
  ASSERT_GT(ground.trees().size(), 10u);
  for (const nanommo::Tree& tree : ground.trees()) {
    EXPECT_GE(sky.At(tree.x, tree.z), 0);
    EXPECT_FALSE(sky.Walkable(tree.x, tree.z));
  }
  int boulders = 0;
  for (const nanommo::Rock& rock : ground.rocks()) {
    EXPECT_GE(sky.At(rock.x, rock.z), 0);
    if (rock.size >= nanommo::Terrain::kBoulder) {
      ++boulders;
      EXPECT_FALSE(sky.Walkable(rock.x, rock.z));
    }
  }
  EXPECT_GT(boulders, 0);
}

TEST(SkyIslands, AreGroundForWhatIsAboveThem) {
  nanommo::IslandShape shape = Shape();
  const nanommo::Terrain land(7, shape);
  ASSERT_NE(land.sky(), nullptr);
  EXPECT_FLOAT_EQ(land.HeightUnder(-40.0f, 90.0f, 30.0f),
                  *land.sky()->Top(-40.0f, 30.0f));
  EXPECT_FLOAT_EQ(land.HeightUnder(-40.0f, 50.0f, 30.0f),
                  land.Height(-40.0f, 30.0f));
  EXPECT_FLOAT_EQ(land.HeightUnder(0.0f, 90.0f, 30.0f),
                  land.Height(0.0f, 30.0f));

  shape.sky_islands.clear();
  EXPECT_EQ(nanommo::Terrain(7, std::move(shape)).sky(), nullptr);
}

TEST(SkyIslands, AreWalkedOnAsAStorey) {
  const nanommo::Terrain land(5, Shape());
  const nanommo::SkyIslands& sky = *land.sky();
  int walked = 0;
  int blocked = 0;
  for (float x = -80.0f; x < 60.0f; x += 0.83f) {
    for (float z = -10.0f; z < 70.0f; z += 0.83f) {
      const nanommo::Position at{
          .x = x, .z = z, .storey = nanommo::SkyIslands::kStorey};
      const float in_x = at.x.metres();
      const float in_z = at.z.metres();
      const std::optional<float> top = sky.Top(in_x, in_z);
      EXPECT_EQ(land.OnSkyIsland(at), top.has_value());
      if (!top) {
        continue;
      }
      EXPECT_NEAR(land.Height(at), *top, 2e-3f) << in_x << ", " << in_z;
      const bool free =
          sky.Walkable(in_x, in_z) || IsOverALowStone(sky, in_x, in_z);
      EXPECT_EQ(land.Walkable(at), free) << in_x << ", " << in_z;
      EXPECT_EQ(land.Under(in_x, *top + 1.0f, in_z).storey, at.storey);
      ++(free ? walked : blocked);
    }
  }
  EXPECT_GT(walked, 1000);
  EXPECT_GT(blocked, 20);
}

TEST(SkyIslands, StopAWalkerAtTheirEdge) {
  const nanommo::Terrain land(5, Shape());
  const nanommo::SkyIsland& island = land.sky()->islands()[1];
  for (float turn = 0.0f; turn < 1.0f; turn += 0.05f) {
    const float way_x = std::cos(6.2831853f * turn);
    const float way_z = std::sin(6.2831853f * turn);
    nanommo::Position at{
        .x = island.x, .z = island.z, .storey = nanommo::SkyIslands::kStorey};
    float away = 0.0f;
    while (away < 2.0f * island.reach()) {
      away += 0.1f;
      const nanommo::Coordinate x = island.x + away * way_x;
      const nanommo::Coordinate z = island.z + away * way_z;
      const std::optional<int> storey = land.Step(at, x, z);
      if (!storey) {
        break;
      }
      at = {.x = x, .z = z, .storey = *storey};
    }
    EXPECT_EQ(at.storey, nanommo::SkyIslands::kStorey);
    EXPECT_NEAR(land.sky()->Out(1, at.x.metres(), at.z.metres()), 0.0f, 1.0f)
        << turn;
  }
}

TEST(SkyIslands, AreSolidRockBelowTheirTop) {
  const nanommo::Terrain land(5, Shape());
  const nanommo::SkyIsland& island = land.sky()->islands()[1];
  const float bottom = *land.sky()->Underside(island.x, island.z);
  const float top = *land.sky()->Top(island.x, island.z);
  const auto clear = [&](float from, float to) {
    return land.storeys()->Clear({island.x, from, island.z},
                                 {island.x, to, island.z}, 0.0f);
  };
  EXPECT_FLOAT_EQ(clear(bottom - 9.0f, bottom - 1.0f), 1.0f);
  const float up = clear(bottom - 9.0f, bottom + 9.0f);
  EXPECT_LT(up, 1.0f);
  EXPECT_NEAR(bottom - 9.0f + 18.0f * up, bottom, 2.0f);
  EXPECT_FLOAT_EQ(clear(top + 9.0f, top + 0.5f), 1.0f);
}

TEST(SkyIslands, LeaveTheGroundBelowThemInTheOpen) {
  const nanommo::Terrain land(5, Shape());
  const nanommo::SkyIsland& island = land.sky()->islands()[1];
  const float ground = land.Height(island.x, island.z);
  EXPECT_FLOAT_EQ(land.Top(island.x, island.z, ground), ground);
  EXPECT_FALSE(land.storeys()->Top(island.x, island.z, ground).has_value());
  EXPECT_NEAR(land.Top(island.x, island.z, island.height),
              *land.sky()->Top(island.x, island.z), 1e-3f);
}

TEST(SkyIslands, JoinTheOtherStructuresOfTheLand) {
  nanommo::IslandShape shape = Shape();
  shape.bridges.push_back({.from_x = 0.0f,
                           .from_z = -40.0f,
                           .to_x = 12.0f,
                           .to_z = -40.0f,
                           .width = 3.0f,
                           .rise = 1.0f});
  const nanommo::Terrain land(5, shape);
  ASSERT_EQ(land.storeys()->sites().size(), 3u);
  EXPECT_TRUE(land.Walkable({.x = 6.0f, .z = -40.0f, .storey = 1}));
  const nanommo::SkyIsland& island = land.sky()->islands()[1];
  EXPECT_TRUE(land.Walkable(
      {.x = island.x, .z = island.z, .storey = nanommo::SkyIslands::kStorey}));
}

TEST(SkyIslands, CarryAFlyerOnBouldersAndNotOnTrees) {
  const nanommo::Terrain land(5, Shape());
  const nanommo::SkyIslands& sky = *land.sky();
  const nanommo::Terrain& ground = sky.ground();
  const auto room_over = [&land](float x, float z, float level) {
    return land.RoomAt(nanommo::SkyIslands::kStorey, x, z, level);
  };
  int trees = 0;
  for (const nanommo::Tree& tree : ground.trees()) {
    if (sky.At(tree.x, tree.z) < 0) {
      continue;
    }
    const float tip = ground.Height(tree.x, tree.z) + land.TreeHeight(tree);
    EXPECT_FALSE(room_over(tree.x, tree.z, tip - 1.0f).has_value());
    const std::optional<nanommo::Room> room =
        room_over(tree.x, tree.z, tip + 3.0f);
    ASSERT_TRUE(room.has_value());
    EXPECT_EQ(room->storey, nanommo::SkyIslands::kStorey);
    EXPECT_NEAR(room->under, tip, 0.01f);
    EXPECT_FALSE(room->carries);
    ++trees;
  }
  int boulders = 0;
  for (int r = 0; r < std::ssize(ground.rocks()); ++r) {
    const nanommo::Rock& rock = ground.rocks()[r];
    const nanommo::RockTop& top = ground.RockTopAt(r);
    if (rock.size < nanommo::Terrain::kBoulder || !top.carries ||
        sky.At(rock.x, rock.z) < 0 ||
        top.height < ground.Height(rock.x, rock.z) + 0.5f) {
      continue;
    }
    const std::optional<nanommo::Room> room =
        room_over(rock.x, rock.z, top.height + 3.0f);
    ASSERT_TRUE(room.has_value());
    EXPECT_NEAR(room->under, top.height, 0.01f);
    EXPECT_TRUE(room->carries);
    ++boulders;
  }
  EXPECT_GT(trees, 3);
  EXPECT_GT(boulders, 0);
}
