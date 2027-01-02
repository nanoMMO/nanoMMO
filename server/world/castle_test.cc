#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <random>
#include <set>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/monsters.h"
#include "common/content/npcs.h"
#include "common/content/skills.h"
#include "common/content/world.h"
#include "common/terrain/bridges.h"
#include "common/terrain/lands.h"
#include "common/terrain/paths.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"
#include "server/testing/test_content.h"
#include "server/world/history.h"
#include "server/world/monsters.h"
#include "server/world/npcs.h"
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

Position Under(int storey) {
  const Storeys::Bounds in = Candlemere().castle()->BoundsOf(storey + 1);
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

Position TowerTop() {
  const int top = Candlemere().storeys()->storeys().back();
  const Storeys::Bounds in = Candlemere().castle()->BoundsOf(top);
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
  for (const Position to : {top, Position{.x = 0.0f, .z = -22.0f}}) {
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

TEST(CastleWorld, LeavesAStandingPlayerTurnedWhenTheirPlaceIsRounded) {
  World land = Castle();
  const Position at = Under(0);
  const Coordinate x = Coordinate::FromMillimetres(at.x.millimetres() + 1);
  const Coordinate z = Coordinate::FromMillimetres(at.z.millimetres() + 3);
  land.Join(1, {.x = x, .z = z, .yaw = 2.0f});

  land.Step(kTick);

  const Player& player = land.players().at(1);
  EXPECT_EQ(At(player), at);
  EXPECT_FLOAT_EQ(player.yaw, 2.0f);
  EXPECT_EQ(player.motion, Motion::kIdle);
}

TEST(CastleWorld, KeepsWhoeverWalksItOnAFloorAndOutOfItsWalls) {
  std::mt19937 random(4);
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  const Storeys& storeys = *Candlemere().storeys();
  int walked = 0;
  int climbed = 0;
  for (const int storey : storeys.storeys()) {
    const Storeys::Bounds in = Candlemere().castle()->BoundsOf(storey);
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

TEST(CastleWorld, StopsSkillsAtAFloorBothWays) {
  const Position under = Under(1);
  monsters::Kind kind = testing::Skeleton();
  monsters::Skill& slam = *kind.add_skills();
  slam.set_id(1);
  slam.set_shape(monsters::CIRCLE);
  slam.set_size(3.0f);
  slam.set_telegraph_ms(500);
  slam.set_damage(30);
  slam.set_cooldown_ms(100'000);
  slam.set_range(1.5f);
  World land(
      1, Candlemere(),
      testing::With(
          testing::Sword(), *ParseSkills(R"pb(
            skills {
              id: 1
              name: "Ring"
              level: 1
              effect { cast_ms: 200 hit_ms: 100 reach: 5 damage: 20 all: true }
            }
          )pb")),
      CandlemerePaths());
  const Position over = Over(under);
  land.Join(
      1, {.x = under.x, .z = under.z, .storey = under.storey, .skills = {1}});
  land.Join(2, {.x = over.x, .z = over.z, .storey = over.storey});
  Position beside = under;
  beside.x += 1.0f;
  const uint32_t near =
      land.Spawn(MonsterOf(kind, beside.x, beside.z, beside.storey));
  const uint32_t above = land.Spawn(
      MonsterOf(testing::Skeleton(), beside.x, beside.z, beside.storey + 1));
  land.UseSkill(1, 1);
  for (int tick = 0; tick < 12; ++tick) {
    land.Step(kTick);
  }
  EXPECT_EQ(land.monsters().at(near).health, 50 - 20);
  EXPECT_EQ(land.monsters().at(above).health, 50);
  EXPECT_LE(land.players().at(1).health, 100 - 30);
  EXPECT_GT(land.players().at(2).health, 100 - 30);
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

TEST(BridgeWorld, TakesAHuntOverTheRiver) {
  const world::World world = *ReadWorld(NANOMMO_CONTENT);
  const int meadows = LandNamed("Meadows");
  const Terrain terrain(1 + Lands()[meadows].seed, ShapeOf(world, meadows));
  const Bridge& bridge = terrain.bridges().back();
  const auto beside = [&](float along) {
    const auto [x, z] = bridge.At(along, 6.0f);
    return Position{.x = x, .z = z};
  };
  const Position home = beside(-4.0f);
  const Position over = beside(bridge.length() + 4.0f);
  ASSERT_TRUE(terrain.Walkable(home));
  ASSERT_TRUE(terrain.Walkable(over));
  World land(1, terrain, testing::With(testing::Sword()),
             std::make_shared<Paths>(terrain));
  land.Join(1, {.x = over.x, .z = over.z, .health = 100000});
  Monster skeleton = MonsterOf(testing::Skeleton(), home.x, home.z);
  skeleton.leash = 60.0f;
  skeleton.threat[1] = 10;
  const uint32_t id = land.Spawn(std::move(skeleton));
  bool on_the_deck = false;
  int ticks = 0;
  while (land.monsters().at(id).motion != Motion::kAttack && ticks < 1200) {
    land.Step(kTick);
    ++ticks;
    const Position at = At(land.monsters().at(id));
    ASSERT_TRUE(terrain.Walkable(at));
    on_the_deck |= at.storey == Bridge::kStorey;
  }
  EXPECT_LT(ticks, 1200);
  EXPECT_TRUE(on_the_deck);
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
  EXPECT_NE(land.townsfolk().Buy(1, npc, 1).code(),
            absl::StatusCode::kOutOfRange);
  EXPECT_EQ(land.townsfolk().Buy(2, npc, 1).code(),
            absl::StatusCode::kOutOfRange);
}

TEST(CastleWorld, PicksUpFromTheirFloorAlone) {
  World land = Castle();
  const Position under = Under(0);
  land.Join(1, {.x = under.x, .z = under.z, .storey = under.storey});
  Dropped dropped{.gold = 5, .at = under, .expires = std::chrono::hours(1)};
  ++dropped.at.storey;
  const uint32_t above = land.bags().drops().Add(dropped);
  EXPECT_EQ(land.bags().PickUp(1, above).code(), absl::StatusCode::kOutOfRange);
  EXPECT_EQ(land.bags().PickUpAll(1).code(), absl::StatusCode::kNotFound);
  dropped.at.storey = under.storey;
  const uint32_t beside = land.bags().drops().Add(dropped);
  EXPECT_TRUE(land.bags().PickUp(1, beside).ok());
  land.bags().drops().Add(dropped);
  EXPECT_TRUE(land.bags().PickUpAll(1).ok());
  EXPECT_NE(land.bags().drops().Find(above), nullptr);
}

TEST(CastleWorld, LeavesLootOnTheFloorItsMonsterDiedOn) {
  monsters::Kind kind = testing::Skeleton();
  kind.set_max_health(10);
  kind.mutable_gold()->set_min(5);
  kind.mutable_gold()->set_max(5);
  World land(1, Candlemere(),
             testing::With(testing::Sword(), {}, {.kinds = {{1, kind}}}),
             CandlemerePaths());
  const Position floor = Under(0);
  const Position over{.x = floor.x, .z = floor.z, .storey = floor.storey + 1};
  land.Join(1, {.x = over.x, .z = over.z, .storey = over.storey});
  land.Pick(1, land.Spawn(MonsterOf(kind, over.x, over.z, over.storey)));
  land.SetInput(1, 0.0f, 0.0f, false, true);
  for (int tick = 0; tick < 40; ++tick) {
    land.Step(kTick);
  }
  ASSERT_EQ(land.bags().drops().all().size(), 1u);
  const Position at = land.bags().drops().all().begin()->second.at;
  EXPECT_EQ(at.storey, over.storey);
  EXPECT_TRUE(Candlemere().Walkable(at));
  EXPECT_TRUE(land.bags().PickUpAll(1).ok());
}

TEST(CastleWorld, HasItsPeopleAndMonstersWhereAPlayerCanWalkToThem) {
  const Content content = *ReadContent(NANOMMO_CONTENT);
  const int land = LandNamed("Candlemere");
  World castle(1, Candlemere(), std::make_shared<const Content>(content),
               CandlemerePaths());
  SpawnNpcs(castle, land, content.npcs);
  SpawnMonsters(castle, land, content);
  std::set<int> storeys;
  const auto reached = [&](const auto& unit) {
    const Position at = At(unit);
    storeys.insert(at.storey);
    EXPECT_TRUE(Candlemere().Walkable(at)) << at.x << ", " << at.z;
    const std::vector<Position> way =
        CandlemerePaths()->Route(Candlemere(), {.x = 0.0f, .z = -22.0f}, at);
    ASSERT_FALSE(way.empty());
    EXPECT_EQ(way.back(), at) << at.x << ", " << at.z << " on " << at.storey;
  };
  EXPECT_EQ(castle.townsfolk().all().size(),
            std::ranges::count(content.npcs.spawns, land,
                               [](const npcs::Spawn& spawn) {
                                 return LandNamed(spawn.land());
                               }));
  EXPECT_GE(castle.townsfolk().all().size(), 4u);
  EXPECT_GE(castle.monsters().size(), 10u);
  for (const auto& [id, npc] : castle.townsfolk().all()) {
    reached(npc);
  }
  for (const auto& [id, monster] : castle.monsters()) {
    reached(monster);
  }
  EXPECT_GE(storeys.size(), 5u);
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
