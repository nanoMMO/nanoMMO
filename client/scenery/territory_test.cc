#include "client/scenery/territory.h"

#include <algorithm>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::Divide;
using nanommo::Territory;

// Meters along the side of a tile.
constexpr float kTile = 512.0f;

Territory TileAt(float x, float z) {
  constexpr float kHalf = kTile / 2.0f;
  return {.west = x - kHalf,
          .north = z - kHalf,
          .east = x + kHalf,
          .south = z + kHalf};
}

}  // namespace

TEST(Territory, HasItsWestAndNorthSides) {
  const Territory tile = TileAt(0.0f, 0.0f);
  EXPECT_TRUE(tile.Has(-256.0f, -256.0f));
  EXPECT_FALSE(tile.Has(256.0f, 0.0f));
  EXPECT_FALSE(tile.Has(0.0f, 256.0f));
  EXPECT_TRUE(Territory().Has(9000.0f, -9000.0f));
}

TEST(SquareOf, IsTheSquareAroundTheMiddle) {
  const nanommo::Terrain terrain(
      1, nanommo::PlainShape(*nanommo::ReadWorld(NANOMMO_CONTENT)),
      {.x = -512.0f, .z = 1024.0f});
  EXPECT_EQ(nanommo::SquareOf(terrain), TileAt(-512.0f, 1024.0f));
}

TEST(Divide, GivesOneLandThePlane) {
  EXPECT_TRUE(Divide({}).empty());
  EXPECT_EQ(Divide(std::vector{TileAt(512.0f, -512.0f)}),
            std::vector{Territory()});
}

TEST(Divide, MeetsAlongTheSharedEdges) {
  const std::vector<Territory> lands = Divide(std::vector{
      TileAt(0.0f, 0.0f), TileAt(0.0f, kTile), TileAt(0.0f, -kTile)});
  EXPECT_EQ(lands[0], (Territory{.north = -256.0f, .south = 256.0f}));
  EXPECT_EQ(lands[1], (Territory{.north = 256.0f}));
  EXPECT_EQ(lands[2], (Territory{.south = -256.0f}));
}

TEST(Divide, MeetsHalfwayOverAGap) {
  const std::vector<Territory> lands =
      Divide(std::vector{TileAt(3.0f * kTile, 0.0f), TileAt(0.0f, 0.0f)});
  EXPECT_EQ(lands[0], (Territory{.west = 768.0f}));
  EXPECT_EQ(lands[1], (Territory{.east = 768.0f}));
}

TEST(Divide, GivesEachPlaceToOneLand) {
  const std::vector<Territory> tiles = {
      TileAt(0.0f, 0.0f), TileAt(kTile, 0.0f), TileAt(0.0f, kTile),
      TileAt(kTile, kTile), TileAt(2.0f * kTile, kTile)};
  const std::vector<Territory> lands = Divide(tiles);
  for (float z = -2000.0f; z <= 2000.0f; z += 64.0f) {
    for (float x = -2000.0f; x <= 2000.0f; x += 64.0f) {
      EXPECT_EQ(
          std::ranges::count_if(
              lands, [&](const Territory& land) { return land.Has(x, z); }),
          1)
          << x << ", " << z;
    }
  }
  for (std::size_t k = 0; k < tiles.size(); ++k) {
    EXPECT_TRUE(lands[k].Has(tiles[k].west, tiles[k].north));
    EXPECT_TRUE(lands[k].Has(tiles[k].east - 1.0f, tiles[k].south - 1.0f));
  }
}

TEST(Divide, LeavesOverlappingTilesToTheFirst) {
  const std::vector<Territory> lands =
      Divide(std::vector{TileAt(0.0f, 0.0f), TileAt(100.0f, 100.0f)});
  EXPECT_TRUE(lands[0].Has(100.0f, 100.0f));
  EXPECT_FALSE(lands[1].Has(100.0f, 100.0f));
}
