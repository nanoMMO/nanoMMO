#include "common/content/continent.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "google/protobuf/text_format.h"
#include "google/protobuf/util/message_differencer.h"
#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "common/terrain/tiles.h"

namespace nanommo {
namespace {

world::World World() { return *ReadWorld(NANOMMO_CONTENT); }

std::string Refusal(const std::function<void(world::Continent&)>& change) {
  world::World world = World();
  change(*world.mutable_continent());
  std::string text;
  EXPECT_TRUE(google::protobuf::TextFormat::PrintToString(world, &text));
  return std::string(ParseWorld(text).status().message());
}

TEST(Continent, HasATileForEachLandOutsideOfTheCopiesAndTheBattle) {
  const world::World world = World();
  const std::vector<Tile> tiles = TilesOf(world);
  int lands = 0;
  for (int land = 0; land < world.lands_size(); ++land) {
    const std::optional<Tile> tile = TileOf(world, land);
    EXPECT_EQ(tile.has_value(), !Lands()[land].dungeon && !Lands()[land].battle)
        << Lands()[land].name;
    if (tile) {
      EXPECT_EQ(tile->land, land);
      ++lands;
    }
  }
  ASSERT_EQ(tiles.size(), lands);
  EXPECT_EQ(Lands()[tiles[0].land].name, "Candlemere");
  EXPECT_EQ(tiles[0].middle.z, -512.0f);
  EXPECT_EQ(tiles[1].land, 0);
  EXPECT_EQ(tiles[1].middle.x, 0.0f);
  EXPECT_EQ(tiles[1].middle.z, 0.0f);
  EXPECT_EQ(Lands()[tiles[2].land].name, "Ashlands");
  EXPECT_EQ(tiles[2].middle.z, 512.0f);
}

TEST(Continent, LeavesALandAsItIsUntilTheJoinedOneIsAskedFor) {
  const world::World world = World();
  for (int land = 0; land < world.lands_size(); ++land) {
    EXPECT_TRUE(ShapeOf(world, land).join.empty());
    const bool on_its_own = !TileOf(world, land);
    EXPECT_EQ(JoinedShapeOf(world, land).join.empty(), on_its_own);
    EXPECT_EQ(google::protobuf::util::MessageDifferencer::Equals(
                  JoinedLandOf(world, land), LandOf(world, land)),
              on_its_own);
  }
  EXPECT_EQ(JoinedShapeOf(world, 0).join.seams.size(), 2);
  EXPECT_EQ(JoinedShapeOf(world, 1).join.seams.size(), 1);
}

TEST(Continent, GivesBothTilesOfASeamTheSameNumbers) {
  const world::World world = World();
  const std::vector<Tile> tiles = TilesOf(world);
  for (std::size_t k = 1; k < tiles.size(); ++k) {
    const Seam north =
        JoinedShapeOf(world, tiles[k - 1].land).join.seams.back();
    const Seam south = JoinedShapeOf(world, tiles[k].land).join.seams.front();
    EXPECT_EQ(north.z, tiles[k].middle.z - 256.0f);
    EXPECT_EQ(north.z, south.z);
    EXPECT_EQ(north.sea_floor, south.sea_floor);
    EXPECT_EQ(north.dyke.width, south.dyke.width);
    EXPECT_EQ(north.dyke.gap, south.dyke.gap);
    ASSERT_EQ(north.neck.line.size(), south.neck.line.size());
    for (std::size_t i = 0; i < north.neck.line.size(); ++i) {
      EXPECT_EQ(north.neck.line[i].x, south.neck.line[i].x);
      EXPECT_EQ(north.neck.line[i].z, south.neck.line[i].z);
    }
  }
}

TEST(Continent, JoinsTheRoadsOfTheLands) {
  const world::World world = World();
  // From the closest place of the land's own roads, or where players come back
  // to life in Candlemere.
  const auto from_roads = [&world](int land, Place at) {
    float closest = 1e9f;
    for (const world::Road& road : LandOf(world, land).roads()) {
      for (const world::Place& through : road.through()) {
        closest = std::min(closest,
                           std::hypot(through.x() - at.x, through.z() - at.z));
      }
    }
    return closest;
  };
  for (const Tile& tile : TilesOf(world)) {
    const world::Land alone = LandOf(world, tile.land);
    const world::Land joined = JoinedLandOf(world, tile.land);
    SCOPED_TRACE(joined.name());
    const int seams = tile.land == 0 ? 2 : 1;
    ASSERT_EQ(joined.roads_size(), alone.roads_size() + seams);
    for (int k = alone.roads_size(); k < joined.roads_size(); ++k) {
      const world::Road& road = joined.roads(k);
      EXPECT_GT(road.width(), 0.0f);
      EXPECT_NE(road.earth(), 0u);
      const world::Place& first = road.through(0);
      const world::Place& last = road.through(road.through_size() - 1);
      const bool north = first.z() < -256.0f;
      EXPECT_TRUE(north || last.z() > 256.0f);
      const world::Place& inner = north ? last : first;
      EXPECT_LT(from_roads(tile.land, {.x = inner.x(), .z = inner.z()}), 1.0f)
          << inner.x() << ", " << inner.z();
    }
  }
}

TEST(Continent, TakesTheColumnsAwayWhereANeckComesUp) {
  const world::World world = World();
  const int ashlands = LandNamed("Ashlands");
  const auto stands = [](const world::Land& land, float x, float z) {
    return std::ranges::any_of(land.landmarks(),
                               [x, z](const world::Landmark& landmark) {
                                 return landmark.x() == x && landmark.z() == z;
                               });
  };
  const world::Land alone = LandOf(world, ashlands);
  const world::Land joined = JoinedLandOf(world, ashlands);
  EXPECT_TRUE(stands(alone, -10.0f, -206.0f));
  EXPECT_FALSE(stands(joined, -10.0f, -206.0f));
  EXPECT_TRUE(stands(joined, 136.0f, -167.0f));
  EXPECT_EQ(joined.landmarks_size(), alone.landmarks_size() - 1);
  EXPECT_EQ(JoinedLandOf(world, 0).landmarks_size(),
            LandOf(world, 0).landmarks_size());
}

TEST(Continent, NeedsItsTilesInARowFromNorthToSouth) {
  EXPECT_EQ(Refusal([](auto&) {}), "");
  EXPECT_EQ(
      Refusal([](auto& continent) { continent.mutable_tiles(2)->set_z(514); }),
      "the continent has Ashlands at 0, 514, which need to be multiples "
      "of 512");
  EXPECT_EQ(
      Refusal([](auto& continent) { continent.mutable_tiles(2)->set_z(1024); }),
      "the continent has Ashlands at 0, 1024, which needs to be 512 m "
      "south of Meadows");
  EXPECT_EQ(Refusal([](auto& continent) {
              continent.mutable_tiles(2)->set_land("Atlantis");
            }),
            "the continent has a tile of \"Atlantis\", which isn't in the file "
            "or has one already");
  EXPECT_EQ(Refusal([](auto& continent) {
              continent.mutable_tiles(2)->set_land("Meadows");
            }),
            "the continent has a tile of \"Meadows\", which isn't in the file "
            "or has one already");
  EXPECT_EQ(Refusal([](auto& continent) {
              continent.mutable_tiles(2)->set_land("Crypt");
            }),
            "the continent has a tile of Crypt, which players have copies of "
            "or a server for");
  EXPECT_EQ(
      Refusal([](auto& continent) { continent.mutable_necks()->RemoveLast(); }),
      "the continent has 3 tiles and 1 necks, which needs two tiles or "
      "more and a neck between each two");
  EXPECT_EQ(Refusal([](auto& continent) { continent.set_sea_floor(0.0f); }),
            "the continent has a sea_floor at 0, which needs to be below 0");
}

TEST(Continent, NeedsNecksThatReachBothLands) {
  EXPECT_EQ(Refusal([](auto& continent) {
              continent.mutable_necks(0)->set_height(0.0f);
            }),
            "the neck from Candlemere to Meadows is 80 m wide and 0 m high, "
            "which need to be above 0");
  EXPECT_NE(Refusal([](auto& continent) {
              continent.mutable_necks(0)->set_south_z(-100.0f);
            }).find("which needs to be along its road from -506 to -138"),
            std::string::npos);
  EXPECT_NE(
      Refusal([](auto& continent) {
        continent.mutable_necks(1)->mutable_south()->mutable_through(0)->set_x(
            -9.0f);
      }).find("which need to meet at the seam, where z is 256"),
      std::string::npos);
  EXPECT_NE(
      Refusal([](auto& continent) {
        continent.mutable_necks(1)->mutable_south()->mutable_through(2)->set_z(
            200.0f);
      }).find("which is outside of Ashlands"),
      std::string::npos);
  EXPECT_NE(
      Refusal([](auto& continent) {
        continent.mutable_necks(1)->mutable_south()->mutable_through(2)->set_z(
            270.0f);
      }).find("which needs to be south of the place before it"),
      std::string::npos);
  EXPECT_NE(Refusal([](auto& continent) {
              continent.mutable_necks(1)->mutable_north()->clear_width();
            }).find("which needs a width above 0 and two places or more"),
            std::string::npos);
  EXPECT_NE(Refusal([](auto& continent) {
              continent.mutable_necks(1)->mutable_north()->set_lanterns(1.0f);
            }).find("a lantern each 1 m"),
            std::string::npos);
}

TEST(Continent, NeedsADykeBetweenWaterAndLava) {
  EXPECT_EQ(Refusal([](auto& continent) {
              continent.mutable_necks(1)->clear_dyke();
            }),
            "the neck from Meadows to Ashlands has water on one side and lava "
            "on the other, which need a dyke between them");
  EXPECT_NE(Refusal([](auto& continent) {
              continent.mutable_necks(1)->mutable_dyke()->set_highest(1.0f);
            }).find("which need to be above 0 and go up"),
            std::string::npos);
  EXPECT_NE(Refusal([](auto& continent) {
              continent.mutable_necks(1)->mutable_dyke()->set_gap(2.0f);
            })
                .find("which needs to be wider than the road and narrower than "
                      "the neck"),
            std::string::npos);
}

TEST(Continent, IsInTheClientsHashButForTheLookOfItsRoads) {
  Content content = *ReadContent(NANOMMO_CONTENT);
  const uint64_t hash = ClientHash(content);
  world::Continent::Neck& neck =
      *content.world.mutable_continent()->mutable_necks(0);
  neck.mutable_north()->set_earth(0x123456FF);
  neck.mutable_south()->set_lanterns(9.0f);
  EXPECT_EQ(ClientHash(content), hash);
  neck.set_width(70.0f);
  EXPECT_NE(ClientHash(content), hash);
}

}  // namespace
}  // namespace nanommo
