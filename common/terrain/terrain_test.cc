#include "common/terrain/terrain.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <vector>

#include "common/terrain/lands.h"
#include "gtest/gtest.h"

namespace {

// FNV-1a, over the bits of every corner's height, and of where every tree
// stands.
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

  // A comma inside square brackets still splits a macro's arguments, so each
  // read goes in parentheses.
  EXPECT_EQ((grid[1, 0]), 7);
  EXPECT_EQ(cells[3], 7);
  EXPECT_DEATH((grid[0, 3]), "outside");
}

TEST(Terrain, IsTheSameIslandOnEveryMachine) {
  const nanommo::Terrain island(1);

  EXPECT_EQ(Fingerprint(island), 794791217u);
  EXPECT_NE(Fingerprint(nanommo::Terrain(2)), Fingerprint(island));
}

TEST(Terrain, HasLandInTheMiddleAndSeaAtTheEdge) {
  const nanommo::Terrain island(1);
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

TEST(Terrain, GrowsAFewTallTreesAndGiantsWithRoomAroundThem) {
  for (const nanommo::Land& land : nanommo::kLands) {
    const nanommo::Terrain island(1 + land.seed, land.wading, land.clearing,
                                  land.islet, land.shape);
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
    EXPECT_GT(tall, 0) << land.name;
    EXPECT_GT(giants, 0) << land.name;
  }
}

TEST(Terrain, GrowsNoTreeInTheClearing) {
  // The lands' sixteen metres, and Campus Martius's field.
  const nanommo::Land& field = nanommo::kLands[nanommo::BattleLand()];
  for (const uint32_t seed : {1, 2}) {
    const nanommo::Terrain island(seed);
    const nanommo::Terrain campus(seed + field.seed, field.wading,
                                  field.clearing);
    EXPECT_FLOAT_EQ(field.clearing, 56.0f);
    EXPECT_TRUE(std::ranges::none_of(island.trees(), [](const auto& tree) {
      return std::hypot(tree.x, tree.z) < nanommo::Terrain::kClearing;
    }));
    EXPECT_TRUE(std::ranges::any_of(island.trees(), [&](const auto& tree) {
      return std::hypot(tree.x, tree.z) < field.clearing;
    }));
    EXPECT_TRUE(std::ranges::none_of(campus.trees(), [&](const auto& tree) {
      return std::hypot(tree.x, tree.z) < field.clearing;
    }));
  }
}

TEST(Terrain, StandsOnTheTrianglesBetweenTheCorners) {
  const nanommo::Terrain island(1);
  const float x = 3 * nanommo::Terrain::kCell - island.half_size();
  const float z = 5 * nanommo::Terrain::kCell - island.half_size();
  const float cell = nanommo::Terrain::kCell;

  EXPECT_FLOAT_EQ(island.Height(x, z), island.Corner(3, 5));
  EXPECT_FLOAT_EQ(island.Height(x + cell / 2, z + cell / 2),
                  (island.Corner(3, 5) + island.Corner(4, 6)) / 2);
}

TEST(Terrain, HasRoomAtEachGate) {
  for (const uint32_t seed : {1, 2, 3}) {
    for (const nanommo::Gate& gate : nanommo::kGates) {
      const nanommo::Land& land = nanommo::kLands[gate.land];
      const nanommo::Terrain island(seed + land.seed, land.wading);
      EXPECT_TRUE(island.Walkable(gate.place.x, gate.place.z));
      // Whichever way a player comes through the twin, they land on the
      // island, out of each of its gates.
      for (float yaw = 0.0f; yaw < 6.3f; yaw += 0.5f) {
        const nanommo::Place arrival =
            nanommo::Arrival(nanommo::Twin(gate), yaw);
        EXPECT_TRUE(island.Walkable(arrival.x, arrival.z));
        for (const nanommo::Gate& other : nanommo::kGates) {
          if (other.land == gate.land) {
            EXPECT_FALSE(nanommo::InGate(other, arrival.x, arrival.z));
          }
        }
      }
    }
  }
}

TEST(Terrain, ComesOutOfTheGateThatLeadsBack) {
  for (const nanommo::Gate& gate : nanommo::kGates) {
    const nanommo::Gate& twin = nanommo::Twin(gate);
    EXPECT_EQ(twin.land, gate.to);
    EXPECT_EQ(twin.to, gate.land);
    const nanommo::Place arrival = nanommo::Arrival(gate, 0.0f);
    EXPECT_FLOAT_EQ(arrival.x, twin.place.x);
    EXPECT_FLOAT_EQ(arrival.z, twin.place.z + nanommo::kArrival);
  }
}

TEST(Terrain, KeepsTheMiddleOfEachLandWhateverItsShape) {
  for (const nanommo::Land& land : nanommo::kLands) {
    // A lake and a town are near the middle, as they're for the players to
    // see.
    const nanommo::Terrain round(
        1 + land.seed, land.wading, land.clearing, land.islet,
        {.lake = land.shape.lake, .town = land.shape.town});
    const nanommo::Terrain shaped(1 + land.seed, land.wading, land.clearing,
                                  land.islet, land.shape);
    // Where players start, and the monsters and the people stand, every
    // 3 m out to 48 m.
    for (int i = -16; i <= 16; ++i) {
      for (int j = -16; j <= 16; ++j) {
        const float x = 3.0f * static_cast<float>(i);
        const float z = 3.0f * static_cast<float>(j);
        if (std::hypot(x, z) <= 48.0f) {
          EXPECT_EQ(shaped.Height(x, z), round.Height(x, z))
              << land.name << " at " << x << ", " << z;
        }
      }
    }
    // And further out, the shape is the land's own.
    float changed = 0.0f;
    for (int i = -30; i <= 30; ++i) {
      const float x = 8.0f * static_cast<float>(i);
      changed = std::max(changed, std::abs(shaped.Height(x, 150.0f) -
                                           round.Height(x, 150.0f)));
    }
    EXPECT_GT(changed, 1.0f) << land.name;
  }
}

TEST(Terrain, LaysTheSameRocksEachTime) {
  const nanommo::Land& land = nanommo::kLands[0];
  const nanommo::Terrain one(1 + land.seed, land.wading, land.clearing,
                             land.islet, land.shape);
  const nanommo::Terrain again(1 + land.seed, land.wading, land.clearing,
                               land.islet, land.shape);
  const nanommo::Terrain other(2 + land.seed, land.wading, land.clearing,
                               land.islet, land.shape);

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
  for (const nanommo::Land& land : nanommo::kLands) {
    for (const uint32_t seed : {1, 2}) {
      const nanommo::Terrain island(seed + land.seed, land.wading,
                                    land.clearing, land.islet, land.shape);
      const float middle = std::max(land.clearing, land.shape.town);
      int boulders = 0;
      int smaller = 0;
      int in_the_middle = 0;
      int in_the_sea = 0;
      int in_a_trunk = 0;
      for (const nanommo::Rock& rock : island.rocks()) {
        (rock.size >= nanommo::Terrain::kBoulder ? boulders : smaller) += 1;
        in_the_middle += std::hypot(rock.x, rock.z) < middle ? 1 : 0;
        in_the_sea +=
            island.Height(rock.x, rock.z) <= nanommo::Terrain::kSeaLevel ? 1
                                                                         : 0;
        const auto trunk = [&](const nanommo::Tree& tree) {
          return std::hypot(tree.x - rock.x, tree.z - rock.z) <
                 nanommo::Terrain::TrunkReach(tree) + 0.4f * rock.size;
        };
        in_a_trunk += std::ranges::any_of(island.trees(), trunk) ? 1 : 0;
      }
      // Hundreds of stones and rocks, and some tens of boulders.
      EXPECT_GT(smaller, 300) << land.name;
      EXPECT_GT(boulders, 40) << land.name;
      EXPECT_LT(boulders, smaller) << land.name;
      EXPECT_EQ(in_the_middle, 0) << land.name;
      EXPECT_EQ(in_the_sea, 0) << land.name;
      EXPECT_EQ(in_a_trunk, 0) << land.name;
    }
  }
}

TEST(Terrain, StopsPlayersAtBouldersAndLetsThemStepOverStones) {
  const nanommo::Terrain island(1);
  std::vector<nanommo::Rock> boulders;
  for (const nanommo::Rock& rock : island.rocks()) {
    if (rock.size >= nanommo::Terrain::kBoulder) {
      boulders.push_back(rock);
    }
  }
  ASSERT_FALSE(boulders.empty());
  // In each boulder's middle, and halfway to its side whichever way.
  for (const nanommo::Rock& boulder : boulders) {
    const float half = nanommo::Terrain::RockReach(boulder) / 2.0f;
    EXPECT_FALSE(island.Walkable(boulder.x, boulder.z));
    EXPECT_FALSE(island.Walkable(boulder.x + half, boulder.z));
    EXPECT_FALSE(island.Walkable(boulder.x, boulder.z - half));
  }
  // A stone away from the boulders is underfoot, like the ground round it.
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
