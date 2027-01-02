#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <numbers>
#include <random>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/world.h"
#include "common/terrain/coordinate.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "server/world/monsters.h"
#include "server/world/npcs.h"
#include "server/world/walking.h"
#include "server/world/world.h"

namespace nanommo {
namespace {

constexpr std::chrono::milliseconds kTick(50);

// Meters. A tile away on both axes, to tell one mixed up from the other.
constexpr Place kMiddle{.x = -512.0f, .z = 512.0f};

Position Moved(Position at) {
  at.x += kMiddle.x;
  at.z += kMiddle.z;
  return at;
}

/// Meters between a unit of the land around (0, 0) and the same one of the
/// other land.
float Apart(const auto& home, const auto& moved) {
  const Position at = Moved(At(home));
  return std::hypot(moved.x - at.x, moved.z - at.z);
}

/// The world of a land around (0, 0) and of the same land around kMiddle.
class MiddleTest : public ::testing::TestWithParam<const char*> {
 protected:
  static const Content& Files() {
    static const Content content = *ReadContent(NANOMMO_CONTENT);
    return content;
  }

  static int Land() { return LandNamed(GetParam()); }

  static Terrain LandAround(Place middle) {
    return Terrain(1 + Lands()[Land()].seed, ShapeOf(Files().world, Land()),
                   middle);
  }

  static void People(World& world) {
    SpawnMonsters(world, Land(), Files().monsters);
    SpawnNpcs(world, Land(), Files().npcs);
    LightFires(world, Land(), Files().world);
    SetBlights(world, Land(), Files());
  }

  World home_{1, LandAround({}), std::make_shared<const Content>(Files())};
  World moved_{1, LandAround(kMiddle),
               std::make_shared<const Content>(Files())};
};

TEST_P(MiddleTest, HasTheSameMonstersAndTownsfolk) {
  People(home_);
  People(moved_);
  ASSERT_GT(home_.monsters().size(), 10u);
  ASSERT_EQ(moved_.monsters().size(), home_.monsters().size());
  for (const auto& [id, monster] : home_.monsters()) {
    const Monster& other = moved_.monsters().at(id);
    EXPECT_EQ(other.kind, monster.kind);
    EXPECT_LE(Apart(monster, other), 0.002f);
  }
  ASSERT_EQ(moved_.townsfolk().all().size(), home_.townsfolk().all().size());
  for (const auto& [id, npc] : home_.townsfolk().all()) {
    const Npc& other = moved_.townsfolk().all().at(id);
    EXPECT_LE(Apart(npc, other), 0.002f) << npc.name;
    EXPECT_EQ(other.round.size(), npc.round.size()) << npc.name;
  }
}

TEST_P(MiddleTest, HasTheSameCorruptedGround) {
  People(home_);
  People(moved_);
  Blights home = home_.blights().front();
  Blights moved = moved_.blights().front();
  std::mt19937 random(7);
  std::mt19937 again(7);
  std::size_t most = 0;
  for (int second = 0; second < 2000; ++second) {
    home.Step(std::chrono::seconds(1), home_.terrain(), random);
    moved.Step(std::chrono::seconds(1), moved_.terrain(), again);
    ASSERT_EQ(moved.patches().size(), home.patches().size());
    most = std::max(most, home.patches().size());
    for (std::size_t k = 0; k < home.patches().size(); ++k) {
      ASSERT_NEAR(moved.patches()[k].x, home.patches()[k].x + kMiddle.x, 1e-3f);
      ASSERT_NEAR(moved.patches()[k].z, home.patches()[k].z + kMiddle.z, 1e-3f);
    }
  }
  EXPECT_EQ(most > 0, GroundOf(Files().corruption, GetParam()) != nullptr);
}

TEST_P(MiddleTest, IsWalkedAndSwumTheSameWay) {
  std::mt19937 random(3);
  const float edge = home_.terrain().edge();
  std::uniform_real_distribution<float> place(-edge, edge);
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  // Of 600. A player goes round a trunk in steps of a centimeter, and where one
  // of them ends on the edge the last bit of a float decides. Under a floating
  // island, as under all structures, there are more steps to a tick.
  constexpr int kMostApart = 48;
  int swims = 0;
  int apart = 0;
  int strayed = 0;
  int unlike = 0;
  for (int k = 0; k < 600; ++k) {
    const Position from{.x = place(random), .z = place(random)};
    const float turn = 2.0f * std::numbers::pi_v<float> * unit(random);
    const bool run = unit(random) < 0.7f;
    const int jump = static_cast<int>(60.0f * unit(random));
    const int dash = static_cast<int>(60.0f * unit(random));
    home_.Join(1, {.name = "alice", .x = from.x, .z = from.z});
    const Position there = Moved(from);
    moved_.Join(1, {.name = "alice", .x = there.x, .z = there.z});
    const Player& one = home_.players().at(1);
    const Player& other = moved_.players().at(1);
    bool swam = false;
    for (int tick = 0; tick < 60; ++tick) {
      for (World* world : {&home_, &moved_}) {
        world->SetInput(1, std::sin(turn), std::cos(turn), run, false, 0.0f,
                        tick >= jump ? 1 : 0, false, tick >= dash ? 1 : 0,
                        turn);
        world->Step(kTick);
      }
      swam |= home_.terrain().Swims(At(one));
    }
    swims += swam ? 1 : 0;
    apart += Apart(one, other) > 0.02f ? 1 : 0;
    strayed += Apart(one, other) > 1.0f ? 1 : 0;
    unlike += other.motion != one.motion ? 1 : 0;
  }
  EXPECT_GT(swims, 20);
  EXPECT_LE(apart, kMostApart);
  // One of them dashes past the trunk.
  EXPECT_LE(strayed, 3);
  EXPECT_LE(unlike, 1);
}

TEST_P(MiddleTest, KeepsPlayersInsideItsEdge) {
  const Terrain& land = moved_.terrain();
  const float edge = land.edge();
  const Position far = WorldGround(land).Inside(-2000.0f, 2000.0f);
  EXPECT_EQ(far.x, Coordinate(kMiddle.x - edge));
  EXPECT_EQ(far.z, Coordinate(kMiddle.z + edge));
  const Position middle = WorldGround(land).Inside(kMiddle.x, kMiddle.z);
  EXPECT_EQ(middle.x, Coordinate(kMiddle.x));
  EXPECT_EQ(middle.z, Coordinate(kMiddle.z));

  // The current carries a swimmer back from the rim.
  moved_.Join(1, {.name = "alice", .x = far.x, .z = far.z});
  ASSERT_TRUE(land.Swims(At(moved_.players().at(1))));
  for (int tick = 0; tick < 100; ++tick) {
    moved_.Step(kTick);
  }
  EXPECT_GT(moved_.players().at(1).x, far.x);
  EXPECT_LT(moved_.players().at(1).z, far.z);
}

TEST_P(MiddleTest, TakesInAPlayerFromNowhereAtItsMiddle) {
  moved_.Join(1, {.name = "alice", .x = 4000.0f, .z = 4000.0f});
  const Player& alice = moved_.players().at(1);
  EXPECT_LT(moved_.terrain().FromMiddle(alice.x.metres(), alice.z.metres()),
            30.0f);
}

INSTANTIATE_TEST_SUITE_P(Lands, MiddleTest,
                         ::testing::Values("Meadows", "Ashlands", "Candlemere"),
                         [](const auto& land) { return land.param; });

}  // namespace
}  // namespace nanommo
