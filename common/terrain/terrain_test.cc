#include "common/terrain/terrain.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/storeys.h"

namespace {
const nanommo::world::World& World() {
  static const auto* const world = [] {
    std::ifstream file(std::string(NANOMMO_CONTENT) + "/world.txtpb");
    std::ostringstream text;
    text << file.rdbuf();
    return new nanommo::world::World(*nanommo::ParseWorld(text.str()));
  }();
  return *world;
}

nanommo::Terrain Plain(uint32_t seed) {
  return nanommo::Terrain(seed, nanommo::PlainShape(World()));
}

nanommo::IslandShape Shape(int land) { return nanommo::ShapeOf(World(), land); }

nanommo::Terrain Island(uint32_t seed, int land) {
  return nanommo::Terrain(seed + nanommo::Lands()[land].seed, Shape(land));
}

uint32_t Fingerprint(const nanommo::Terrain& terrain) {
  uint32_t hash = 2166136261u;
  const auto add = [&hash](float value) {
    hash ^= std::bit_cast<uint32_t>(value);
    hash *= 16777619u;
  };
  for (int j = 0; j <= terrain.cells(); ++j) {
    for (int i = 0; i <= terrain.cells(); ++i) {
      add(terrain.Corner(i, j));
    }
  }
  for (const nanommo::Tree& tree : terrain.trees()) {
    add(tree.x);
    add(tree.z);
  }
  return hash;
}

}  // namespace

TEST(GridDeathTest, ReadsByRowAndColumnAndStopsOutsideThem) {
  std::vector<int> cells(2 * 3);
  const nanommo::Grid<int> grid(cells.data(), 2, 3);
  grid[1, 0] = 7;

  EXPECT_EQ((grid[1, 0]), 7);
  EXPECT_EQ(cells[3], 7);
  EXPECT_DEATH((grid[0, 3]), "outside");
}

TEST(Terrain, IsTheSameIslandOnEveryMachine) {
  const nanommo::Terrain island = Plain(1);

  EXPECT_EQ(Fingerprint(island), 111549168u);
  EXPECT_NE(Fingerprint(Plain(2)), Fingerprint(island));
}

TEST(Terrain, HasLandInTheMiddleAndSeaAtTheEdge) {
  const nanommo::Terrain island = Plain(1);
  const float edge = island.half_size();

  EXPECT_GT(island.Height(0.0f, 0.0f), nanommo::Terrain::kSeaLevel);
  EXPECT_LT(island.Height(edge, 0.0f), nanommo::Terrain::kSeaLevel);
  EXPECT_LT(island.Height(-edge, -edge), nanommo::Terrain::kSeaLevel);
  EXPECT_TRUE(island.Walkable(0.0f, 0.0f));
  EXPECT_FALSE(island.Walkable(island.edge(), 0.0f));
  EXPECT_FALSE(island.Walkable(edge + 1.0f, 0.0f));
  ASSERT_FALSE(island.trees().empty());
  const nanommo::Tree& tree = island.trees().front();
  EXPECT_FALSE(island.Walkable(tree.x, tree.z));
}

TEST(Terrain, SwimsWhereTheBedIsDeeperThanAPlayerFloats) {
  const nanommo::Terrain island = Island(1, 0);
  const float floats = island.shape().liquid.floats;
  int swum = 0;
  for (float x = -60.0f; x <= -34.0f; x += 0.25f) {
    const nanommo::Position at{.x = x, .z = 20.0f};
    const float bed = island.Height(x, 20.0f);
    EXPECT_EQ(island.Swims(at), bed < -floats);
    EXPECT_FLOAT_EQ(island.Rest(at), std::max(bed, -floats));
    EXPECT_FLOAT_EQ(island.Level(at), island.Rest(at));
    EXPECT_FLOAT_EQ(island.Depth(at), std::max(-island.Rest(at), 0.0f));
    swum += island.Swims(at) ? 1 : 0;
  }
  EXPECT_GT(swum, 20);
  EXPECT_FALSE(nanommo::Terrain().Swims({.x = 0.0f, .z = 0.0f}));
}

TEST(Terrain, ClampsAHeightToTheBedAndTheGround) {
  const nanommo::Terrain island = Island(1, 0);
  const auto level = [&island](float x, float height) {
    return island.Level(island.Clamped({.x = x, .z = 20.0f, .height = height}));
  };
  const float bed = island.Height(-53.0f, 20.0f);
  EXPECT_NEAR(level(-53.0f, -20.0f), bed, 0.001f);
  EXPECT_NEAR(level(-53.0f, 5.0f), 5.0f - island.shape().liquid.floats, 0.001f);
  EXPECT_NEAR(level(-53.0f, -0.6f), -island.shape().liquid.floats - 0.6f,
              0.001f);
  EXPECT_FLOAT_EQ(level(0.0f, -3.0f), island.Height(0.0f, 20.0f));
  EXPECT_FLOAT_EQ(level(0.0f, 3.0f), island.Height(0.0f, 20.0f) + 3.0f);
}

TEST(Terrain, KeepsAPlaceInTheSeaAndPutsOneOnTheGroundOnIts) {
  const nanommo::Terrain island = Island(1, 0);
  const auto sea = island.Placed({.x = -220.0f, .z = 0.0f, .height = -2.0f});
  ASSERT_TRUE(sea.has_value());
  EXPECT_EQ(sea->x, nanommo::Coordinate(-220.0f));
  EXPECT_EQ(sea->height, nanommo::Coordinate(-2.0f));
  const auto land = island.Placed({.x = 0.0f, .z = 20.0f, .height = -2.0f});
  ASSERT_TRUE(land.has_value());
  EXPECT_EQ(land->height, nanommo::Coordinate());
  EXPECT_FALSE(island.Walkable(-220.0f, 0.0f));
}

TEST(Terrain, KeepsSwimmersInsideTheEdge) {
  for (int land = 0; land < std::ssize(nanommo::Lands()); ++land) {
    const nanommo::Terrain island = Island(1, land);
    EXPECT_FALSE(island.Swimmable(island.edge() + 0.1f, 0.0f));
    EXPECT_FALSE(island.Passable(0.0f, -island.edge() - 0.1f,
                                 nanommo::Terrain::kAnyDepth, 0.0f));
  }
}

TEST(Terrain, GrowsAFewTallTreesAndGiantsWithRoomAroundThem) {
  for (int land = 0; land < std::ssize(nanommo::Lands()); ++land) {
    const nanommo::Terrain island = Island(1, land);
    const std::string& name = nanommo::Lands()[land].name;
    int tall = 0;
    int giants = 0;
    for (const nanommo::Tree& tree : island.trees()) {
      tall += tree.scale >= 1.6f && tree.scale < 3.5f ? 1 : 0;
      if (tree.scale < 3.5f) {
        continue;
      }
      ++giants;
      const float reach = nanommo::Terrain::TrunkReach(tree);
      EXPECT_GT(reach, nanommo::Terrain::kTrunk);
      EXPECT_FALSE(island.Walkable(tree.x + reach - 0.1f, tree.z));
      EXPECT_TRUE(std::ranges::none_of(island.trees(), [&](const auto& other) {
        return other.scale < tree.scale &&
               std::hypot(other.x - tree.x, other.z - tree.z) < reach + 1.5f;
      }));
    }
    EXPECT_GT(tall, 0) << name;
    EXPECT_GT(giants, 0) << name;
  }
}

TEST(Terrain, GrowsEachLandsWildSpeciesByTheirWeights) {
  std::array<int, 9> grown{};
  for (uint32_t seed = 1; seed <= 6; ++seed) {
    const nanommo::Terrain meadows =
        Island(seed, nanommo::LandNamed("Meadows"));
    for (const nanommo::Tree& tree : meadows.trees()) {
      ASSERT_GE(tree.wild, 0);
      ASSERT_LT(tree.wild, 9);
      ++grown[static_cast<std::size_t>(tree.wild)];
    }
  }
  const auto share = [](int some, int other) {
    return static_cast<float>(some) / static_cast<float>(some + other);
  };
  EXPECT_NEAR(share(grown[1], grown[0]), 5.0f / 9.0f, 0.06f);
  EXPECT_NEAR(share(grown[4], grown[1]), 1.0f / 6.0f, 0.04f);
  EXPECT_NEAR(share(grown[6], grown[7]), 4.0f / 7.0f, 0.08f);
  const nanommo::Terrain ashlands = Island(1, nanommo::LandNamed("Ashlands"));
  EXPECT_FALSE(ashlands.trees().empty());
  EXPECT_TRUE(std::ranges::all_of(
      ashlands.trees(),
      [](const nanommo::Tree& tree) { return tree.wild == 0; }));
  nanommo::IslandShape plain = Shape(nanommo::LandNamed("Meadows"));
  plain.wild.clear();
  plain.old_wood.wild.clear();
  const nanommo::Terrain bare(1, plain);
  EXPECT_TRUE(std::ranges::all_of(
      bare.trees(), [](const nanommo::Tree& tree) { return tree.wild == -1; }));
}

TEST(Terrain, GrowsMostTreesBesideOneOfTheirSpecies) {
  const nanommo::Terrain meadows = Island(1, nanommo::LandNamed("Meadows"));
  const std::vector<nanommo::Tree>& trees = meadows.trees();
  int alike = 0;
  for (const nanommo::Tree& tree : trees) {
    const auto away = [&tree](const nanommo::Tree& other) {
      return &other == &tree ? std::numeric_limits<float>::max()
                             : std::hypot(other.x - tree.x, other.z - tree.z);
    };
    alike += std::ranges::min_element(trees, {}, away)->wild == tree.wild;
  }
  EXPECT_GT(static_cast<float>(alike) / static_cast<float>(trees.size()), 0.5f);
}

TEST(Terrain, HasRoomOverATreeFromItsTipOn) {
  nanommo::IslandShape shape = Shape(nanommo::LandNamed("Meadows"));
  shape.wild_heights = {6.0f, 4.0f, 5.0f, 7.0f, 5.5f, 4.5f};
  shape.old_wood.wild_heights = {9.0f, 7.0f, 8.0f};
  const std::array<float, 9> heights = {6.0f, 4.0f, 5.0f, 7.0f, 5.5f,
                                        4.5f, 9.0f, 7.0f, 8.0f};
  const nanommo::Terrain meadows(1, shape);
  for (const nanommo::Tree& tree : meadows.trees()) {
    ASSERT_GE(tree.wild, 0);
    const float tall =
        tree.scale * heights[static_cast<std::size_t>(tree.wild)];
    const float tip = meadows.Height(tree.x, tree.z) + tall;
    EXPECT_FLOAT_EQ(meadows.TreeHeight(tree), tall);
    EXPECT_FALSE(meadows.RoomAt(0, tree.x, tree.z, tip - 0.2f));
    const std::optional<nanommo::Room> over =
        meadows.RoomAt(0, tree.x + 0.1f, tree.z, tip + 0.2f);
    ASSERT_TRUE(over);
    EXPECT_FALSE(over->carries);
    EXPECT_NEAR(over->under, tip, 0.01f);
    EXPECT_NEAR(over->off_x, 1.0f, 0.1f);
  }
}

TEST(Terrain, GrowsNoTreeInTheClearing) {
  const nanommo::IslandShape field = Shape(nanommo::BattleLand());
  nanommo::IslandShape round = nanommo::PlainShape(World());
  round.wading = field.wading;
  round.clearing = field.clearing;
  for (const uint32_t seed : {1, 2}) {
    const nanommo::Terrain island = Plain(seed);
    const nanommo::Terrain campus(
        seed + nanommo::Lands()[nanommo::BattleLand()].seed, round);
    EXPECT_FLOAT_EQ(island.shape().clearing, 16.0f);
    EXPECT_FLOAT_EQ(field.clearing, 140.0f);
    EXPECT_TRUE(std::ranges::none_of(island.trees(), [&](const auto& tree) {
      return std::hypot(tree.x, tree.z) < island.shape().clearing;
    }));
    EXPECT_TRUE(std::ranges::any_of(island.trees(), [&](const auto& tree) {
      return std::hypot(tree.x, tree.z) < field.clearing;
    }));
    EXPECT_TRUE(std::ranges::none_of(campus.trees(), [&](const auto& tree) {
      return std::hypot(tree.x, tree.z) < field.clearing;
    }));
  }
}

TEST(Terrain, GrowsNoTreeBeforeAGateOfTheTown) {
  nanommo::IslandShape open = nanommo::PlainShape(World());
  open.trees.share = 2.0f;
  open.clearing = 20.0f;
  nanommo::IslandShape walled = open;
  walled.town.radius = 20.0f;
  walled.town.way_in = 6.0f;
  const auto before_a_gate = [](const nanommo::Tree& tree) {
    return std::min(std::abs(tree.x), std::abs(tree.z)) < 5.5f &&
           std::max(std::abs(tree.x), std::abs(tree.z)) < 32.0f;
  };
  int grown = 0;
  for (const uint32_t seed : {1, 2, 3}) {
    const nanommo::Terrain without(seed, open);
    const nanommo::Terrain with(seed, walled);
    grown += std::ranges::count_if(without.trees(), before_a_gate);
    EXPECT_TRUE(std::ranges::none_of(with.trees(), before_a_gate));
    EXPECT_GT(with.trees().size(), without.trees().size() / 2);
  }
  EXPECT_GT(grown, 0);
}

TEST(Terrain, StandsOnTheTrianglesBetweenTheCorners) {
  const nanommo::Terrain island = Plain(1);
  const float x = 3 * nanommo::Terrain::kCell - island.half_size();
  const float z = 5 * nanommo::Terrain::kCell - island.half_size();
  const float cell = nanommo::Terrain::kCell;

  EXPECT_FLOAT_EQ(island.Height(x, z), island.Corner(3, 5));
  EXPECT_FLOAT_EQ(island.Height(x + cell / 2, z + cell / 2),
                  (island.Corner(3, 5) + island.Corner(4, 6)) / 2);
}

TEST(Terrain, HasRoomAtEachGate) {
  for (const uint32_t seed : {1, 2, 3}) {
    for (const nanommo::Gate& gate : nanommo::Gates()) {
      nanommo::IslandShape round = nanommo::PlainShape(World());
      round.wading = Shape(gate.land).wading;
      const nanommo::Terrain island(seed + nanommo::Lands()[gate.land].seed,
                                    round);
      EXPECT_TRUE(island.Walkable(gate.place.x, gate.place.z));
      for (float yaw = 0.0f; yaw < 6.3f; yaw += 0.5f) {
        const nanommo::Place arrival =
            nanommo::Arrival(nanommo::Twin(gate), yaw);
        EXPECT_TRUE(island.Walkable(arrival.x, arrival.z));
        EXPECT_EQ(nanommo::GateInReach(gate.land, arrival.x, arrival.z),
                  nullptr);
      }
    }
  }
}

TEST(Terrain, FindsTheGateInReach) {
  for (const nanommo::Gate& gate : nanommo::Gates()) {
    const auto [x, z] = gate.place;
    EXPECT_EQ(nanommo::GateBetween(gate.land, gate.to), &gate);
    EXPECT_EQ(nanommo::GateInReach(gate.land, x, z), &gate);
    EXPECT_EQ(nanommo::GateInReach(gate.land, x + 2.4f, z), &gate);
    EXPECT_EQ(nanommo::GateInReach(gate.land, x + 2.6f, z), nullptr);
    EXPECT_EQ(nanommo::GateBetween(gate.land, gate.land), nullptr);
  }
}

TEST(Terrain, ComesOutOfTheGateThatLeadsBack) {
  for (const nanommo::Gate& gate : nanommo::Gates()) {
    const nanommo::Gate& twin = nanommo::Twin(gate);
    EXPECT_EQ(twin.land, gate.to);
    EXPECT_EQ(twin.to, gate.land);
    const nanommo::Place arrival = nanommo::Arrival(gate, 0.0f);
    const float way = twin.facing.value_or(0.0f);
    EXPECT_FLOAT_EQ(arrival.x,
                    twin.place.x + nanommo::kArrival * std::sin(way));
    EXPECT_FLOAT_EQ(arrival.z,
                    twin.place.z + nanommo::kArrival * std::cos(way));
  }
}

TEST(Terrain, KeepsTheMiddleOfEachLandWhateverItsShape) {
  for (int land = 0; land < std::ssize(nanommo::Lands()); ++land) {
    const nanommo::IslandShape own = Shape(land);
    const nanommo::Terrain round(1 + nanommo::Lands()[land].seed,
                                 {.wading = own.wading,
                                  .clearing = own.clearing,
                                  .dunes = own.dunes,
                                  .lake = own.lake,
                                  .town = own.town,
                                  .relief = own.relief,
                                  .channels = own.channels,
                                  .crag = own.crag,
                                  .canyons = own.canyons,
                                  .pads = own.pads,
                                  .bridges = own.bridges});
    const nanommo::Terrain shaped = Island(1, land);
    const std::string& name = nanommo::Lands()[land].name;
    for (int i = -16; i <= 16; ++i) {
      for (int j = -16; j <= 16; ++j) {
        const float x = 3.0f * static_cast<float>(i);
        const float z = 3.0f * static_cast<float>(j);
        if (std::hypot(x, z) <= 48.0f) {
          EXPECT_EQ(shaped.Height(x, z), round.Height(x, z))
              << name << " at " << x << ", " << z;
        }
      }
    }
    float changed = 0.0f;
    for (int i = -30; i <= 30; ++i) {
      const float x = 8.0f * static_cast<float>(i);
      changed = std::max(changed, std::abs(shaped.Height(x, 150.0f) -
                                           round.Height(x, 150.0f)));
    }
    if (!nanommo::Lands()[land].dungeon) {
      EXPECT_GT(changed, 1.0f) << name;
    }
  }
}

TEST(Terrain, RaisesDunesThatFallOffFasterThanTheyRise) {
  nanommo::IslandShape shape = nanommo::PlainShape(World());
  const nanommo::Terrain flat(1, shape);
  // The wind blows to the east.
  shape.dunes = {.height = 10.0f, .apart = 40.0f, .turn = 0.0f};
  const nanommo::Terrain sandy(1, shape);
  const auto dune = [&](int i, int j) {
    return sandy.Corner(i, j) - flat.Corner(i, j);
  };
  const int middle = flat.cells() / 2;
  int rises = 0;
  int falls = 0;
  float highest = 0.0f;
  // Corners from the end of the clearing to the start of the coast.
  for (int j = middle - 25; j <= middle + 25; ++j) {
    for (int i = middle + 20; i <= middle + 40; ++i) {
      const float here = dune(i, j);
      EXPECT_GE(here, -1e-3f);
      EXPECT_LE(here, 10.001f);
      highest = std::max(highest, here);
      const float step = dune(i + 1, j) - here;
      rises += step > 0.05f ? 1 : 0;
      falls += step < -0.05f ? 1 : 0;
    }
  }
  EXPECT_GT(highest, 6.0f);
  EXPECT_GT(falls, 100);
  EXPECT_GT(rises, falls * 5 / 4);
  // The clearing keeps a share of 0.15 of the hills.
  EXPECT_LE(dune(middle, middle), 1.5f);
}

TEST(Terrain, GrowsAShareOfTheTrees) {
  nanommo::IslandShape shape = nanommo::PlainShape(World());
  const std::size_t all = nanommo::Terrain(1, shape).trees().size();
  shape.trees.share = 0.2f;
  const std::size_t some = nanommo::Terrain(1, shape).trees().size();
  EXPECT_NEAR(static_cast<float>(some) / static_cast<float>(all), 0.2f, 0.04f);
  shape.trees.share = 0.0f;
  EXPECT_TRUE(nanommo::Terrain(1, shape).trees().empty());
}

TEST(Terrain, RunsASquareWallStraightBetweenItsCorners) {
  const nanommo::Town round{.radius = 40.0f, .bulge = 0.1f};
  EXPECT_EQ(round.Side({.x = 3.0f, .z = -4.0f}), 40.0f);
  EXPECT_EQ(round.Square({.x = 3.0f, .z = -4.0f}), 1.0f);
  EXPECT_FLOAT_EQ(round.Farthest(), 44.0f);

  nanommo::Town square = round;
  square.corners = {10.0f, 40.0f, 20.0f, 30.0f};
  for (float along = -9.0f; along <= 29.0f; along += 1.0f) {
    const nanommo::LocalPlace at{.x = along, .z = -40.0f};
    const float out = std::hypot(at.x, at.z);
    EXPECT_NEAR(square.Side(at), out, 1e-3f) << along;
    EXPECT_NEAR(square.Square(at), 40.0f / out, 1e-4f) << along;
  }
  const float diagonal = std::sqrt(2.0f);
  EXPECT_NEAR(square.Side({.x = 1.0f, .z = -1.0f}), 30.0f * diagonal + 10.0f,
              1e-3f);
  EXPECT_NEAR(square.Side({.x = 1.0f, .z = 1.0f}), 40.0f, 1e-3f);
  EXPECT_NEAR(square.Side({.x = -1.0f, .z = 1.0f}), 20.0f * diagonal + 20.0f,
              1e-3f);
  EXPECT_NEAR(square.Side({.x = -1.0f, .z = -1.0f}), 10.0f * diagonal + 30.0f,
              1e-3f);
  EXPECT_NEAR(square.Square({.x = 1.0f, .z = -1.0f}), 1.0f, 1e-3f);
  EXPECT_NEAR(square.Farthest(), 1.1f * (30.0f * diagonal + 10.0f), 1e-3f);
}

TEST(Terrain, IsInTheTownUpToItsEdge) {
  const nanommo::Terrain island = Island(1, 0);
  int inside = 0;
  for (float z = -70.0f; z <= 70.0f; z += 0.5f) {
    for (float x = -70.0f; x <= 70.0f; x += 0.5f) {
      const bool in_town = island.FromMiddle(x, z) < island.TownEdge(x, z);
      ASSERT_EQ(island.InTown(x, z), in_town) << x << ", " << z;
      inside += in_town ? 1 : 0;
    }
  }
  EXPECT_GT(inside, 10000);
}

TEST(Canyons, KeepTheClosestWaysAndCourtsNearAPlace) {
  constexpr float kReach = 6.0f;
  int cut = 0;
  for (int land = 0; land < std::ssize(nanommo::Lands()); ++land) {
    const nanommo::Canyons canyons = Shape(land).canyons;
    if (canyons.empty()) {
      continue;
    }
    ++cut;
    std::size_t most = 0;
    for (float z = -120.0f; z <= 120.0f; z += 2.0f * kReach) {
      for (float x = -120.0f; x <= 120.0f; x += 2.0f * kReach) {
        const nanommo::Canyons near = canyons.Near({.x = x, .z = z}, kReach);
        most = std::max(most, near.ways.size() + near.courts.size());
        for (int k = 0; k < 24; ++k) {
          const float angle = 0.9f * static_cast<float>(k);
          const float out = kReach * static_cast<float>(k) / 23.0f;
          const nanommo::LocalPlace at{.x = x + out * std::cos(angle),
                                       .z = z + out * std::sin(angle)};
          ASSERT_EQ(near.From(at).even, canyons.From(at).even);
          ASSERT_EQ(near.From(at).ragged, canyons.From(at).ragged);
        }
      }
    }
    EXPECT_LT(most, 20) << nanommo::Lands()[land].name;
  }
  EXPECT_GT(cut, 0);
}

TEST(Terrain, CutsTheMeadowsRiverWithFordsWhereTheWaysCrossIt) {
  const nanommo::Terrain meadows = Island(1, 0);
  const float wading = Shape(0).wading;
  constexpr std::array<std::pair<float, float>, 3> kDeep = {
      {{-27.0f, -89.0f}, {-42.0f, -51.0f}, {-39.5f, 46.0f}}};
  for (const auto& [x, z] : kDeep) {
    EXPECT_NEAR(meadows.Height(x, z), -2.5f, 0.01f) << x << ", " << z;
    EXPECT_FALSE(meadows.Walkable(x, z)) << x << ", " << z;
  }
  constexpr std::array<std::pair<float, float>, 2> kFords = {
      {{-55.2f, 0.0f}, {0.0f, 66.0f}}};
  for (const auto& [x, z] : kFords) {
    EXPECT_LT(meadows.Height(x, z), nanommo::Terrain::kSeaLevel)
        << x << ", " << z;
    EXPECT_GT(meadows.Height(x, z), -wading) << x << ", " << z;
    EXPECT_TRUE(meadows.Walkable(x, z)) << x << ", " << z;
  }
}

TEST(Terrain, FallsOffAHillIntoAPoolOfTheSea) {
  for (int land = 0; land < 2; ++land) {
    const nanommo::Terrain terrain = Island(1, land);
    ASSERT_EQ(Shape(land).falls.size(), 1u) << land;
    for (const nanommo::Fall& fall : Shape(land).falls) {
      const auto [tx, tz] =
          fall.At(-fall.back() / 2.0f, fall.width / 2.0f + 3.5f);
      EXPECT_GT(terrain.Height(tx, tz), fall.height - 0.1f) << land;
      const auto [bx, bz] = fall.At(-0.8f * fall.back(), 0.0f);
      EXPECT_NEAR(terrain.Height(bx, bz), fall.height - 0.4f, 0.15f) << land;
      const auto [gx, gz] = fall.At(-3.0f, 0.0f);
      EXPECT_LT(terrain.Height(gx, gz), fall.height - 0.6f) << land;
      const auto [nx, nz] = fall.At(-0.5f, 0.0f);
      EXPECT_LT(terrain.Height(nx, nz), fall.height / 2.0f) << land;
      const auto [wx, wz] = fall.At(-2.0f, fall.width / 2.0f + 5.0f);
      EXPECT_GT(terrain.Height(wx, wz), fall.height - 0.5f) << land;
      const auto [px, pz] = fall.At(0.35f * fall.pool, 0.0f);
      EXPECT_LT(terrain.Height(px, pz), -1.0f) << land;
      EXPECT_FALSE(terrain.Walkable(px, pz)) << land;
      nanommo::IslandShape without = Shape(land);
      without.falls.clear();
      const nanommo::Terrain bare(1 + nanommo::Lands()[land].seed, without);
      for (int i = -30; i <= 30; ++i) {
        for (int j = -30; j <= 30; ++j) {
          const float x = 8.0f * static_cast<float>(i);
          const float z = 8.0f * static_cast<float>(j);
          if (std::hypot(x - fall.x, z - fall.z) > 60.0f) {
            ASSERT_EQ(terrain.Height(x, z), bare.Height(x, z))
                << land << " at " << x << ", " << z;
          }
        }
      }
      for (const nanommo::Tree& tree : terrain.trees()) {
        const auto [out, across] = fall.Out(tree.x, tree.z);
        EXPECT_FALSE(out > -fall.back() && out < fall.pool &&
                     std::abs(across) < fall.width / 2.0f + 2.0f)
            << land << ": " << tree.x << ", " << tree.z;
      }
    }
  }
}

TEST(Terrain, LaysTheSameRocksEachTime) {
  const nanommo::Terrain one = Island(1, 0);
  const nanommo::Terrain again = Island(1, 0);
  const nanommo::Terrain other = Island(2, 0);

  ASSERT_FALSE(one.rocks().empty());
  ASSERT_EQ(one.rocks().size(), again.rocks().size());
  for (std::size_t r = 0; r < one.rocks().size(); ++r) {
    EXPECT_EQ(one.rocks()[r].x, again.rocks()[r].x);
    EXPECT_EQ(one.rocks()[r].z, again.rocks()[r].z);
    EXPECT_EQ(one.rocks()[r].size, again.rocks()[r].size);
    EXPECT_EQ(one.rocks()[r].seed, again.rocks()[r].seed);
  }
  EXPECT_NE(one.rocks().front().x, other.rocks().front().x);
}

TEST(Terrain, LaysRocksAndBouldersOutsideTheMiddleTheSeaAndTheTrunks) {
  for (int land = 0; land < std::ssize(nanommo::Lands()); ++land) {
    const std::string& name = nanommo::Lands()[land].name;
    for (const uint32_t seed : {1, 2}) {
      const nanommo::Terrain island = Island(seed, land);
      const float middle =
          std::max(island.shape().clearing, island.shape().town.radius);
      int boulders = 0;
      int smaller = 0;
      int in_the_middle = 0;
      int in_the_sea = 0;
      int in_a_trunk = 0;
      for (const nanommo::Rock& rock : island.rocks()) {
        (rock.size >= nanommo::Terrain::kBoulder ? boulders : smaller) += 1;
        in_the_middle += std::hypot(rock.x, rock.z) < middle ? 1 : 0;
        const nanommo::Crag& crag = island.shape().crag;
        const float past = crag.ragged + crag.cliff + 4.0f;
        const bool on_crag = crag.top > 0.0f &&
                             std::abs(rock.x - crag.x) < crag.half_x + past &&
                             std::abs(rock.z - crag.z) < crag.half_z + past;
        in_the_sea += !on_crag && island.Height(rock.x, rock.z) <=
                                      nanommo::Terrain::kSeaLevel
                          ? 1
                          : 0;
        const auto trunk = [&](const nanommo::Tree& tree) {
          return std::hypot(tree.x - rock.x, tree.z - rock.z) <
                 nanommo::Terrain::TrunkReach(tree) + 0.4f * rock.size;
        };
        in_a_trunk += std::ranges::any_of(island.trees(), trunk) ? 1 : 0;
      }
      if (island.shape().canyons.empty()) {
        EXPECT_GT(smaller, 300) << name;
        EXPECT_GT(boulders, 40) << name;
      }
      EXPECT_LT(boulders, smaller) << name;
      EXPECT_EQ(in_the_middle, 0) << name;
      EXPECT_EQ(in_the_sea, 0) << name;
      EXPECT_EQ(in_a_trunk, 0) << name;
    }
  }
}

TEST(Terrain, StopsPlayersAtBouldersAndLetsThemStepOverStones) {
  const nanommo::Terrain island = Plain(1);
  std::vector<nanommo::Rock> boulders;
  for (const nanommo::Rock& rock : island.rocks()) {
    if (rock.size >= nanommo::Terrain::kBoulder) {
      boulders.push_back(rock);
    }
  }
  ASSERT_FALSE(boulders.empty());
  for (const nanommo::Rock& boulder : boulders) {
    const float half = nanommo::Terrain::RockReach(boulder) / 2.0f;
    EXPECT_FALSE(island.Walkable(boulder.x, boulder.z));
    EXPECT_FALSE(island.Walkable(boulder.x + half, boulder.z));
    EXPECT_FALSE(island.Walkable(boulder.x, boulder.z - half));
  }
  int stepped = 0;
  for (const nanommo::Rock& rock : island.rocks()) {
    const bool alone = std::ranges::none_of(boulders, [&](const auto& boulder) {
      return std::hypot(boulder.x - rock.x, boulder.z - rock.z) < 5.0f;
    });
    if (rock.size < nanommo::Terrain::kBoulder && alone) {
      EXPECT_TRUE(island.Walkable(rock.x, rock.z)) << rock.x << ", " << rock.z;
      ++stepped;
    }
  }
  EXPECT_GT(stepped, 100);
}
