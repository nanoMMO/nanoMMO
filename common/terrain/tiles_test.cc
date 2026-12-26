#include "common/terrain/tiles.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <queue>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/continent.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"

namespace nanommo {
namespace {

const world::World& World() {
  static const world::World world = *ReadWorld(NANOMMO_CONTENT);
  return world;
}

/// The tiles of the game with a world seed, from north to south.
class ContinentTest : public ::testing::TestWithParam<uint32_t> {
 protected:
  enum { kCandlemere, kMeadows, kAshlands };

  static const std::vector<Terrain>& Tiles() {
    static std::map<uint32_t, std::vector<Terrain>> made;
    std::vector<Terrain>& tiles = made[GetParam()];
    if (tiles.empty()) {
      for (const Tile& tile : TilesOf(World())) {
        tiles.emplace_back(GetParam() + Lands()[tile.land].seed,
                           JoinedShapeOf(World(), tile.land), tile.middle);
      }
    }
    return tiles;
  }

  static const Terrain& TileAt(float z) {
    return Tiles()[z < -256.0f  ? kCandlemere
                   : z < 256.0f ? kMeadows
                                : kAshlands];
  }

  /// Between the northern tile and the next one.
  static const Seam& SeamAfter(int tile) {
    return Tiles()[tile].shape().join.seams.back();
  }
};

TEST_P(ContinentTest, MeetsAtItsSeamsToTheBit) {
  for (std::size_t k = 1; k < Tiles().size(); ++k) {
    const Terrain& north = Tiles()[k - 1];
    const Terrain& south = Tiles()[k];
    for (int i = 0; i <= north.cells(); ++i) {
      ASSERT_EQ(north.CornerAt(i, north.cells()).x, south.CornerAt(i, 0).x);
      ASSERT_EQ(north.CornerAt(i, north.cells()).z, south.CornerAt(i, 0).z);
      ASSERT_EQ(std::bit_cast<uint32_t>(north.Corner(i, north.cells())),
                std::bit_cast<uint32_t>(south.Corner(i, 0)))
          << "corner " << i << " of the seam at " << SeamAfter(k - 1).z;
    }
  }
}

TEST_P(ContinentTest, KeepsTheGroundOfTheLandsAwayFromTheSeams) {
  for (const Tile& tile : TilesOf(World())) {
    const Terrain& joined = TileAt(tile.middle.z);
    const Terrain alone(GetParam() + Lands()[tile.land].seed,
                        ShapeOf(World(), tile.land), tile.middle);
    int kept = 0;
    for (int j = 0; j <= joined.cells(); ++j) {
      for (int i = 0; i <= joined.cells(); ++i) {
        const Place at = joined.CornerAt(i, j);
        const bool far = std::ranges::none_of(
            joined.shape().join.seams, [at](const Seam& seam) {
              return std::abs(at.z - seam.z) < 80.0f ||
                     FromRoute(seam.neck.line, at.x, at.z).first < 116.0f;
            });
        if (far) {
          ASSERT_EQ(joined.Corner(i, j), alone.Corner(i, j))
              << at.x << ", " << at.z;
          ++kept;
        }
      }
    }
    EXPECT_GT(kept, 20000);
  }
}

TEST_P(ContinentTest, HasNecksToWalkOver) {
  struct Sea {
    int tile;
    std::vector<std::pair<float, float>> between;
  };
  // Without the shores of the lands and the dyke.
  for (const auto& [tile, between] :
       {Sea{kCandlemere, {{-268.0f, -185.0f}}},
        Sea{kMeadows, {{195.0f, 222.0f}, {290.0f, 312.0f}}}}) {
    const Seam& seam = SeamAfter(tile);
    SCOPED_TRACE(seam.z);
    for (const Place& at : seam.neck.line) {
      EXPECT_GE(TileAt(at.z).Height(at.x, at.z), 2.0f) << at.x << ", " << at.z;
      EXPECT_LE(TileAt(at.z).Height(at.x, at.z), 7.0f) << at.x << ", " << at.z;
    }
    float widths = 0.0f;
    int slices = 0;
    for (const Place& at : seam.neck.line) {
      if (std::ranges::none_of(between, [&at](const auto& sea) {
            return at.z > sea.first && at.z < sea.second;
          })) {
        continue;
      }
      const auto shore = [&](float step) {
        float x = at.x;
        while (std::abs(x) < 250.0f && TileAt(at.z).Height(x, at.z) > 0.0f) {
          x += step;
        }
        return x;
      };
      const float width = shore(0.5f) - shore(-0.5f);
      EXPECT_GT(width, 55.0f) << "at " << at.z;
      EXPECT_LT(width, 105.0f) << "at " << at.z;
      widths += width;
      ++slices;
    }
    EXPECT_NEAR(widths / static_cast<float>(slices), 80.0f, 12.0f);
  }
}

TEST_P(ContinentTest, KeepsTreesAndRocksOffTheRoads) {
  int beside = 0;
  for (const Terrain& tile : Tiles()) {
    for (const Tree& tree : tile.trees()) {
      const float off = tile.FromNeckRoads(tree.x, tree.z);
      ASSERT_GT(off, Terrain::TrunkReach(tree)) << tree.x << ", " << tree.z;
      beside += off < 12.0f ? 1 : 0;
    }
    for (const Rock& rock : tile.rocks()) {
      ASSERT_GT(tile.FromNeckRoads(rock.x, rock.z), Terrain::RockReach(rock))
          << rock.x << ", " << rock.z;
    }
    for (const NeckRoad& road : tile.shape().join.roads) {
      for (const Place& at : road.through) {
        if (std::abs(tile.Local(at.x, at.z).z) < tile.edge()) {
          EXPECT_TRUE(tile.Walkable(at.x, at.z)) << at.x << ", " << at.z;
        }
      }
    }
  }
  EXPECT_GT(beside, 60);
}

TEST_P(ContinentTest, KeepsWaterFromLavaWithADyke) {
  const Terrain& north = Tiles()[kMeadows];
  const Terrain& south = Tiles()[kAshlands];
  const float seam = SeamAfter(kMeadows).z;
  float way = 0.0f;
  float highest = 0.0f;
  for (float x = -255.5f; x <= 255.5f; x += 0.25f) {
    const float height = north.Height(x, seam);
    ASSERT_GT(height, 1.5f) << x;
    highest = std::max(highest, height);
    const auto open = [x](const Terrain& tile, float z) {
      return tile.Passable(x, z, Terrain::kAnyDepth, tile.Height(x, z));
    };
    if (open(north, seam - 0.5f) || open(south, seam + 0.5f)) {
      ASSERT_LT(north.FromNeckRoads(x, seam), 25.0f) << x;
      way += 0.25f;
    }
  }
  EXPECT_GT(way, 14.0f);
  EXPECT_LT(way, 40.0f);
  EXPECT_GT(highest, 6.0f);
  EXPECT_LT(highest, 14.0f);
}

TEST_P(ContinentTest, ShowsTheDesertOverTheDyke) {
  // From the eyes of a player on the Meadows' southern shore.
  constexpr float kEyes = 1.7f;
  int looks = 0;
  int seen = 0;
  for (float x = -150.0f; x <= 100.0f; x += 5.0f) {
    float shore = 100.0f;
    while (shore < 224.0f && Tiles()[kMeadows].Height(x, shore) > 0.5f) {
      shore += 0.5f;
    }
    if (shore >= 224.0f) {
      continue;
    }
    const float eyes = Tiles()[kMeadows].Height(x, shore) + kEyes;
    const auto steepest = [&](float from, float to) {
      float most = -1.0f;
      for (float z = from; z < to; z += 1.0f) {
        most = std::max(most, (TileAt(z).Height(x, z) - eyes) / (z - shore));
      }
      return most;
    };
    ++looks;
    seen += steepest(310.0f, 500.0f) > steepest(shore + 1.0f, 310.0f) ? 1 : 0;
  }
  EXPECT_GT(looks, 30);
  EXPECT_GT(seen, looks / 3);
}

TEST_P(ContinentTest, LeavesTheRiverItsWayToTheSea) {
  const Terrain& meadows = Tiles()[kMeadows];
  const int side = meadows.cells() + 1;
  std::vector<bool> wet(static_cast<std::size_t>(side) * side);
  std::queue<std::pair<int, int>> next;
  const auto pour = [&](int i, int j) {
    if (i >= 0 && j >= 0 && i < side && j < side && !wet[j * side + i] &&
        meadows.Corner(i, j) < -0.9f) {
      wet[j * side + i] = true;
      next.emplace(i, j);
    }
  };
  const auto corner = [&meadows](float at) {
    return static_cast<int>((at + meadows.half_size()) / Terrain::kCell);
  };
  // On both sides of the fords at the town.
  pour(corner(-22.0f), corner(-115.0f));
  pour(corner(27.0f), corner(94.0f));
  ASSERT_EQ(next.size(), 2);
  while (!next.empty()) {
    const auto [i, j] = next.front();
    next.pop();
    pour(i - 1, j);
    pour(i + 1, j);
    pour(i, j - 1);
    pour(i, j + 1);
  }
  EXPECT_TRUE(wet[corner(-225.0f) * side + corner(-60.0f)]);
  EXPECT_TRUE(wet[corner(200.0f) * side + corner(80.0f)]);
}

TEST_P(ContinentTest, IsWalkedFromTheGatesOfTheMeadowsToBothOtherLands) {
  // Each path search has one tile, whose last square is closed.
  constexpr float kFromSeam = 1.4f;
  const auto walk = [](int tile, const std::vector<Place>& stops) {
    const Terrain& terrain = Tiles()[tile];
    Paths paths(terrain);
    Position from = PositionOf(stops.front());
    ASSERT_TRUE(terrain.Walkable(from));
    for (std::size_t k = 1; k < stops.size(); ++k) {
      const Position to = PositionOf(stops[k]);
      for (const Position& corner : paths.Route(terrain, from, to)) {
        const float along_x = corner.x - from.x;
        const float along_z = corner.z - from.z;
        const float length = std::hypot(along_x, along_z);
        // The others cross the river on a bridge.
        const bool ground = from.storey == 0 && corner.storey == 0;
        for (float gone = 0.0f; ground && gone < length; gone += 0.25f) {
          const float share = gone / length;
          ASSERT_FALSE(terrain.Swims(
              {.x = from.x + along_x * share, .z = from.z + along_z * share}));
        }
        from = corner;
      }
      ASSERT_LT(std::hypot(from.x - to.x, from.z - to.z), 1.0f)
          << "stops at " << from.x << ", " << from.z << " on the way to "
          << to.x << ", " << to.z;
    }
  };
  const auto gate = [](int tile, int to) {
    const std::vector<Tile> tiles = TilesOf(World());
    const Place at = GateBetween(tiles[tile].land, tiles[to].land)->place;
    const Place place = Tiles()[tile].InWorld({.x = at.x, .z = at.z});
    // Beside it, on the side of the middle.
    return Place{.x = place.x, .z = place.z + 3.0f};
  };
  const auto at_seam = [](int tile, float past) {
    const Seam& seam = SeamAfter(tile);
    const auto on_it = std::ranges::find(seam.neck.line, seam.z, &Place::z);
    const Place at{.x = on_it->x, .z = seam.z + past};
    EXPECT_GT(TileAt(at.z).Height(at.x, at.z), 2.0f);
    EXPECT_NEAR(TileAt(at.z).Height(at.x, at.z),
                TileAt(seam.z).Height(at.x, seam.z), 0.5f);
    return at;
  };
  walk(kMeadows, {gate(kMeadows, kAshlands),
                  {.x = 0.0f, .z = 150.0f},
                  at_seam(kMeadows, -kFromSeam)});
  walk(kAshlands, {at_seam(kMeadows, kFromSeam), gate(kAshlands, kMeadows)});
  walk(kMeadows, {gate(kMeadows, kCandlemere),
                  {.x = 6.0f, .z = -138.0f},
                  at_seam(kCandlemere, kFromSeam)});
  walk(kCandlemere,
       {at_seam(kCandlemere, -kFromSeam), Tiles()[kCandlemere].middle(),
        gate(kCandlemere, kMeadows)});
}

INSTANTIATE_TEST_SUITE_P(Seeds, ContinentTest, ::testing::Values(1u, 2u));

TEST(Continent, IsTheSameOnEachMachine) {
  uint32_t hash = 2166136261u;
  for (const Tile& tile : TilesOf(World())) {
    const Terrain terrain(1 + Lands()[tile.land].seed,
                          JoinedShapeOf(World(), tile.land), tile.middle);
    for (int j = 0; j <= terrain.cells(); ++j) {
      for (int i = 0; i <= terrain.cells(); ++i) {
        hash ^= std::bit_cast<uint32_t>(terrain.Corner(i, j));
        hash *= 16777619u;
      }
    }
  }
  EXPECT_EQ(hash, 2740055384u);
}

TEST(BlendAt, SharesAPlaceBetweenTheTwoClosestLands) {
  const std::vector<Tile> tiles = {{.land = 4, .middle = {.z = -512.0f}},
                                   {.land = 0},
                                   {.land = 1, .middle = {.z = 512.0f}}};
  for (float z = -900.0f; z <= 900.0f; z += 0.25f) {
    const std::array<LandShare, 2> blend = BlendAt(tiles, {.x = 30.0f, .z = z});
    ASSERT_EQ(blend[0].share + blend[1].share, 1.0f) << z;
    ASSERT_GE(blend[0].share, 0.5f) << z;
    const int own = z < -256.0f ? 4 : z < 256.0f ? 0 : 1;
    ASSERT_EQ(blend[0].land, own) << z;
    if (std::abs(std::abs(z) - 256.0f) >= kBlendBand / 2.0f) {
      ASSERT_EQ(blend[0].share, 1.0f) << z;
    } else {
      ASSERT_LT(blend[0].share, 1.0f) << z;
      ASSERT_EQ(blend[1].land, own != 0 ? 0 : z < 0.0f ? 4 : 1) << z;
    }
  }
}

TEST(BlendAt, GoesFromOneLandToTheOtherWithoutAJump) {
  const std::vector<Tile> tiles = {{.land = 0},
                                   {.land = 1, .middle = {.z = 512.0f}}};
  const auto share = [&tiles](float z) {
    const std::array<LandShare, 2> blend = BlendAt(tiles, {.z = z});
    return blend[0].land == 1 ? blend[0].share : blend[1].share;
  };
  EXPECT_EQ(share(208.0f), 0.0f);
  EXPECT_EQ(share(256.0f), 0.5f);
  EXPECT_EQ(share(304.0f), 1.0f);
  for (float z = 200.0f; z < 310.0f; z += 0.5f) {
    ASSERT_GE(share(z + 0.5f), share(z));
    ASSERT_LT(share(z + 0.5f) - share(z), 0.01f);
  }
}

TEST(BlendAt, HasALandByOneTile) {
  const std::array<LandShare, 2> blend =
      BlendAt(std::array{Tile{.land = 3}}, {.z = 255.0f});
  EXPECT_EQ(blend[0].land, 3);
  EXPECT_EQ(blend[0].share, 1.0f);
  EXPECT_EQ(blend[1].share, 0.0f);
}

TEST(TerrainDeathTest, StaysWhereItsJoinIs) {
  EXPECT_DEATH(Terrain(1, JoinedShapeOf(World(), 1)), "can't be moved");
}

}  // namespace
}  // namespace nanommo
