#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <random>
#include <utility>

#include "absl/status/status.h"
#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/paths.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"
#include "server/testing/test_content.h"
#include "server/world/history.h"
#include "server/world/monsters.h"
#include "server/world/walking.h"
#include "server/world/world.h"

namespace nanommo {
namespace {

constexpr std::chrono::milliseconds kTick(50);
constexpr float kSeconds = 0.05f;
constexpr float kPi = 3.14159265f;

const Terrain& Candlemere() {
  static const auto* const kTerrain = [] {
    const world::World world = *ReadWorld(NANOMMO_CONTENT);
    const int land = LandNamed("Candlemere");
    return new Terrain(1 + Lands()[land].seed, ShapeOf(world, land));
  }();
  return *kTerrain;
}

std::shared_ptr<Paths> CandlemerePaths() {
  static const auto kPaths = std::make_shared<Paths>(Candlemere());
  return kPaths;
}

World Castle() {
  return World(1, Candlemere(), testing::With(testing::Sword()),
               CandlemerePaths());
}

bool Roomy(Position at) {
  for (const float x : {-2.0f, 0.0f, 2.0f}) {
    for (const float z : {-2.0f, 0.0f, 2.0f}) {
      if (!Candlemere().Walkable(
              {.x = at.x + x, .z = at.z + z, .storey = at.storey})) {
        return false;
      }
    }
  }
  return true;
}

// Where there's room to stand on the storey and on the one over it.
Position Under(int storey) {
  const Storeys::Bounds in = Candlemere().storeys()->BoundsOf(storey + 1);
  for (float z = in.z0; z < in.z1; z += 0.5f) {
    for (float x = in.x0; x < in.x1; x += 0.5f) {
      const Position at{.x = x, .z = z, .storey = storey};
      if (Roomy(at) && Roomy({.x = x, .z = z, .storey = storey + 1})) {
        return at;
      }
    }
  }
  ADD_FAILURE() << "no room is over another on storey " << storey;
  return {};
}

Position Over(Position at) {
  ++at.storey;
  return at;
}

// The highest floor of the great tower, over its foot.
Position TowerTop() {
  const int top = Candlemere().storeys()->storeys().back();
  const Storeys::Bounds in = Candlemere().storeys()->BoundsOf(top);
  Position best;
  float farthest = 0.0f;
  for (float z = in.z0; z < in.z1; z += 0.5f) {
    for (float x = in.x0; x < in.x1; x += 0.5f) {
      const Position at{.x = x, .z = z, .storey = top};
      const float in_middle =
          std::min({x - in.x0, in.x1 - x, z - in.z0, in.z1 - z});
      if (Candlemere().Walkable(at) && in_middle > farthest) {
        farthest = in_middle;
        best = at;
      }
    }
  }
  return best;
}

TEST(CastleWorld,
     IsWalkedFromTheGateOfTheLandToTheTopOfItsHighestTowerAndBack) {
  World land = Castle();
  land.Join(1, {});
  const Position top = TowerTop();
  ASSERT_GE(top.storey, 6);
  for (const Position to : {top, Position{.x = 0.0f, .z = 10.0f}}) {
    land.WalkTo(1, to);
    float height = Candlemere().Height(At(land.players().at(1)));
    for (int tick = 0; tick < 20 * 240 && At(land.players().at(1)) != to;
         ++tick) {
      land.Step(kTick);
      const Position at = At(land.players().at(1));
      ASSERT_TRUE(Candlemere().Walkable(at)) << at.x << ", " << at.z;
      const float now = Candlemere().Height(at);
      ASSERT_LT(std::abs(now - height), Storeys::kStep)
          << at.x << ", " << at.z << " on " << at.storey;
      height = now;
    }
    const Position at = At(land.players().at(1));
    EXPECT_EQ(at, to) << at.x << ", " << at.z << " on " << at.storey;
  }
}

TEST(CastleWorld, KeepsWhoeverWalksItOnAFloorAndOutOfItsWalls) {
  std::mt19937 random(4);
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  const Storeys& storeys = *Candlemere().storeys();
  int walked = 0;
  int climbed = 0;
  for (const int storey : storeys.storeys()) {
    const Storeys::Bounds in = storeys.BoundsOf(storey);
    for (int tries = 0; tries < 400; ++tries) {
      Position at{.x = std::lerp(in.x0, in.x1, unit(random)),
                  .z = std::lerp(in.z0, in.z1, unit(random)),
                  .storey = storey};
      if (!Candlemere().Walkable(at)) {
        continue;
      }
      ++walked;
      float turn = 2.0f * kPi * unit(random);
      for (int tick = 0; tick < 200; ++tick) {
        if (tick % 20 == 0) {
          turn += unit(random) - 0.5f;
        }
        const Position from = at;
        WalkAlong(Candlemere(), at, std::sin(turn), std::cos(turn), true,
                  kSeconds);
        ASSERT_TRUE(Candlemere().Walkable(at))
            << from.x << ", " << from.z << " on " << from.storey << " to "
            << at.x << ", " << at.z << " on " << at.storey;
        ASSERT_LT(std::abs(Candlemere().Height(at) - Candlemere().Height(from)),
                  Storeys::kStep);
        climbed += at.storey != from.storey ? 1 : 0;
      }
    }
  }
  EXPECT_GT(walked, 500);
  EXPECT_GT(climbed, 20);
}

TEST(CastleWorld, StopsABlowAtAFloor) {
  const Position under = Under(1);
  const auto wounded = [](Position monster, Position player) {
    World land = Castle();
    land.Join(1, {.x = player.x, .z = player.z, .storey = player.storey});
    Monster skeleton =
        MonsterOf(testing::Skeleton(), monster.x, monster.z, monster.storey);
    skeleton.damage = 0;
    skeleton.sight = 0.0f;
    const uint32_t id = land.Spawn(std::move(skeleton));
    land.Pick(1, id);
    land.SetInput(1, 0.0f, 0.0f, false, true);
    for (int tick = 0; tick < 40; ++tick) {
      land.Step(kTick);
      land.SetInput(1, 0.0f, 0.0f, false, false);
    }
    return land.monsters().at(id).health < land.monsters().at(id).max_health;
  };
  Position beside = under;
  beside.x += 1.0f;
  EXPECT_TRUE(wounded(beside, under));
  EXPECT_FALSE(wounded(Over(beside), under));
  EXPECT_FALSE(wounded(beside, Over(under)));
  EXPECT_TRUE(wounded(Over(beside), Over(under)));
}

TEST(CastleWorld, HidesPlayersOnOneFloorFromMonstersOnAnother) {
  const Position under = Under(1);
  Monster monster =
      MonsterOf(testing::Skeleton(), under.x, under.z, under.storey);
  monster.home_x = under.x;
  monster.home_z = under.z;
  const auto spots = [&](Position at) {
    const IdMap<Player> players = {
        {1, {.x = at.x + 1.0f, .z = at.z, .storey = at.storey}}};
    return Spot(monster, players, {1}, Candlemere()) == 1u;
  };
  EXPECT_TRUE(spots(under));
  EXPECT_FALSE(spots(Over(under)));
}

TEST(CastleWorld, TakesAHuntUpItsStairs) {
  const Position home = Under(1);
  const Position up = Over(home);
  World land = Castle();
  land.Join(1, {.x = up.x, .z = up.z, .storey = up.storey, .health = 100000});
  Monster skeleton =
      MonsterOf(testing::Skeleton(), home.x, home.z, home.storey);
  skeleton.leash = 60.0f;
  skeleton.threat[1] = 10;
  const uint32_t id = land.Spawn(std::move(skeleton));
  int ticks = 0;
  while (land.monsters().at(id).motion != Motion::kAttack && ticks < 1200) {
    land.Step(kTick);
    ++ticks;
    ASSERT_TRUE(Candlemere().Walkable(At(land.monsters().at(id))));
  }
  EXPECT_LT(ticks, 1200);
  EXPECT_EQ(land.monsters().at(id).storey, up.storey);
}

TEST(CastleWorld, TalksToAnNpcOnTheirFloorAlone) {
  const Position under = Under(1);
  World land = Castle();
  const uint32_t npc = land.Spawn(Npc{.name = "Librarian",
                                      .x = under.x + 1.0f,
                                      .z = under.z,
                                      .storey = under.storey,
                                      .talks = true,
                                      .sells = {{1, 2}}});
  land.Join(1, {.x = under.x, .z = under.z, .storey = under.storey});
  land.Join(2, {.x = under.x, .z = under.z, .storey = under.storey + 1});
  EXPECT_NE(land.Buy(1, npc, 1).code(), absl::StatusCode::kOutOfRange);
  EXPECT_EQ(land.Buy(2, npc, 1).code(), absl::StatusCode::kOutOfRange);
}

TEST(CastleWorld, SendsAPlayerWithoutAFloorToTheOneUnderThem) {
  const Position under = Under(1);
  World land = Castle();
  land.Join(1, {.x = under.x, .z = under.z, .storey = 12});
  const Position at = At(land.players().at(1));
  EXPECT_EQ(at.x, under.x);
  EXPECT_LE(at.storey, 1);
  EXPECT_TRUE(Candlemere().Walkable(at));
}

TEST(CastleWorld, HistoryKeepsTheStorey) {
  History history;
  history.Record(1, std::chrono::seconds(1), {.x = 0.0f, .storey = 1});
  history.Record(1, std::chrono::seconds(2), {.x = 1.0f, .storey = 2});
  EXPECT_EQ(history.At(1, std::chrono::milliseconds(1300))->storey, 1);
  EXPECT_EQ(history.At(1, std::chrono::milliseconds(1800))->storey, 2);
}

}  // namespace
}  // namespace nanommo
