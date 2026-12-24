#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/monsters.h"
#include "common/content/npcs.h"
#include "common/content/world.h"
#include "common/terrain/house_rooms.h"
#include "common/terrain/lands.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"
#include "server/testing/test_content.h"
#include "server/world/monsters.h"
#include "server/world/npcs.h"
#include "server/world/world.h"

namespace nanommo {
namespace {

constexpr std::chrono::milliseconds kTick(50);

const Content& Files() {
  static const auto* const kContent =
      new Content(*ReadContent(NANOMMO_CONTENT));
  return *kContent;
}

const Terrain& Meadows() {
  static const auto* const kTerrain = [] {
    const int land = LandNamed("Meadows");
    return new Terrain(1 + Lands()[land].seed, ShapeOf(Files().world, land));
  }();
  return *kTerrain;
}

std::shared_ptr<Paths> MeadowPaths() {
  static const auto kPaths = std::make_shared<Paths>(Meadows());
  return kPaths;
}

bool Indoors(Position at) {
  return Meadows().RoomWith(at.x.metres(), at.z.metres(), HouseRoom::kWall) >=
         0;
}

bool Reached(Position at, Position to) {
  return at.storey == to.storey && std::hypot(at.x - to.x, at.z - to.z) < 0.03f;
}

TEST(HouseWorld, IsWalkedFromTheSquareIntoEachRoomAndBack) {
  World land(1, Meadows(), testing::With(testing::Sword()), MeadowPaths());
  land.Join(1, {.x = 0.0f, .z = 6.0f});
  const std::vector<HouseRoom>& rooms = Meadows().rooms();
  ASSERT_GE(rooms.size(), 30u);
  for (std::size_t k = 0; k < rooms.size(); k += 5) {
    const auto [x, z] = rooms[k].At(0.0f, -0.4f);
    for (const Position to :
         {Position{.x = x, .z = z, .storey = HouseRoom::kStorey},
          Position{.x = 0.0f, .z = 6.0f}}) {
      land.WalkTo(1, to);
      for (int tick = 0;
           tick < 20 * 60 && !Reached(At(land.players().at(1)), to); ++tick) {
        land.Step(kTick);
        const Position at = At(land.players().at(1));
        ASSERT_TRUE(Meadows().Walkable(at)) << at.x << ", " << at.z;
      }
      const Position at = At(land.players().at(1));
      EXPECT_TRUE(Reached(at, to))
          << at.x << ", " << at.z << " for the house at " << rooms[k].x << ", "
          << rooms[k].z;
    }
  }
}

TEST(HouseWorld, PutsACharacterBackIntoTheRoomThatItLeftFrom) {
  World land(1, Meadows(), testing::With(testing::Sword()), MeadowPaths());
  for (const HouseRoom& room : Meadows().rooms()) {
    const auto [x, z] = room.At(0.3f, -0.3f);
    land.Join(1, {.x = x, .z = z});
    const Position at = At(land.players().at(1));
    EXPECT_EQ(at.storey, HouseRoom::kStorey);
    EXPECT_EQ(at.x, Coordinate(x));
    EXPECT_EQ(at.z, Coordinate(z));
    land.WalkTo(1, {.x = 0.0f, .z = 6.0f});
    land.Step(kTick);
    EXPECT_FALSE(land.players().at(1).way.empty());
    land.Leave(1);
  }
}

TEST(HouseWorld, StandsTheTownsfolkAndTheMonstersOfTheFilesOutdoors) {
  const int index = LandNamed("Meadows");
  World land(1, Meadows(), std::make_shared<const Content>(Files()),
             MeadowPaths());
  SpawnNpcs(land, index, Files().npcs);
  SpawnMonsters(land, index, Files().monsters);
  EXPECT_EQ(land.townsfolk().all().size(),
            std::ranges::count(Files().npcs.spawns, index,
                               [](const npcs::Spawn& spawn) {
                                 return LandNamed(spawn.land());
                               }));
  ASSERT_GE(land.monsters().size(), 10u);
  for (int tick = 0; tick < 20 * 90; ++tick) {
    land.Step(kTick);
    for (const auto& [id, npc] : land.townsfolk().all()) {
      const Position at = At(npc);
      ASSERT_TRUE(Meadows().Walkable(at)) << at.x << ", " << at.z;
      ASSERT_FALSE(Indoors(at)) << at.x << ", " << at.z;
    }
    for (const auto& [id, monster] : land.monsters()) {
      ASSERT_FALSE(Indoors(At(monster)));
    }
  }
}

TEST(HouseWorld, KeepsMonstersThatWanderAwayFromTheDoors) {
  const int index = LandNamed("Meadows");
  World land(1, Meadows(), std::make_shared<const Content>(Files()),
             MeadowPaths());
  SpawnMonsters(land, index, Files().monsters);
  for (const auto& [id, monster] : land.monsters()) {
    for (const HouseRoom& room : Meadows().rooms()) {
      EXPECT_GT(std::hypot(monster.home_x.metres() - room.x,
                           monster.home_z.metres() - room.z),
                monster.wander + std::hypot(room.half_x, room.half_z));
    }
  }
}

}  // namespace
}  // namespace nanommo
