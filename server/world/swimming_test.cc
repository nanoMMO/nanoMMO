#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/items.h"
#include "common/content/monsters.h"
#include "common/content/skills.h"
#include "common/content/world.h"
#include "common/protocol/places.h"
#include "common/terrain/bridges.h"
#include "common/terrain/lands.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"
#include "server/testing/test_content.h"
#include "server/world/monsters.h"
#include "server/world/walking.h"
#include "server/world/world.h"

namespace nanommo {
namespace {

constexpr std::chrono::milliseconds kTick(50);
constexpr float kSeconds = 0.05f;

constexpr float kRiverZ = 20.0f;
constexpr float kWestBank = -62.0f;
constexpr float kMidRiver = -53.0f;
constexpr float kEastBank = -41.0f;

constexpr float kLavaX = 6.0f;
constexpr float kShoreZ = 149.0f;
constexpr float kInLavaZ = 162.0f;

struct Island {
  Terrain terrain;
  std::shared_ptr<Paths> paths;
};

const Island& Named(const std::string& name) {
  static auto* const kIslands = new std::map<std::string, Island>();
  const auto found = kIslands->find(name);
  if (found != kIslands->end()) {
    return found->second;
  }
  const world::World world = *ReadWorld(NANOMMO_CONTENT);
  const int land = LandNamed(name);
  Terrain terrain(1 + Lands()[land].seed, ShapeOf(world, land));
  auto paths = std::make_shared<Paths>(terrain);
  return kIslands->emplace(name, Island{std::move(terrain), std::move(paths)})
      .first->second;
}

World On(const std::string& name, SkillTable skills = {}) {
  const Island& island = Named(name);
  return World(1, island.terrain,
               testing::With(testing::Sword(), std::move(skills)),
               island.paths);
}

void Pass(World& world, float seconds) {
  for (int tick = 0; tick < std::lround(seconds / kSeconds); ++tick) {
    world.Step(kTick);
  }
}

std::vector<std::string> Texts(World& world) {
  std::vector<std::string> texts;
  for (const Notice& notice : world.TakeNotices()) {
    texts.push_back(notice.text);
  }
  return texts;
}

float Metres(float speed, const Terrain& terrain, Position at, bool run) {
  const Position from = at;
  WalkAlong(terrain, at, 0.0f, 1.0f, run, kSeconds);
  return std::hypot(at.x - from.x, at.z - from.z) / kSeconds / speed;
}

uint32_t AddSkeleton(World& world, float x, bool swims, float leash = 40.0f) {
  monsters::Kind kind = testing::Skeleton();
  kind.mutable_fight()->set_sight(20.0f);
  kind.mutable_fight()->set_leash(leash);
  kind.mutable_fight()->set_swims(swims);
  return world.Spawn(MonsterOf(kind, x, kRiverZ));
}

TEST(Swimming, WalkingSlowsWithTheDepthDownToTheSwim) {
  const Terrain& meadows = Named("Meadows").terrain;
  const float pace = meadows.shape().liquid.pace;
  float before = 2.0f;
  float deepest = 0.0f;
  for (float x = kEastBank; x >= kMidRiver; x -= 0.5f) {
    const Position at{.x = x, .z = kRiverZ};
    const float share = Metres(kRunSpeed, meadows, at, true);
    const float depth =
        std::min(meadows.Depth(at) / meadows.shape().liquid.floats, 1.0f);
    EXPECT_NEAR(share, 1.0f - (1.0f - pace) * depth, 0.01f) << x;
    EXPECT_LE(share, before + 0.01f) << x;
    before = share;
    deepest = std::max(deepest, depth);
  }
  EXPECT_EQ(deepest, 1.0f);
  EXPECT_LT(pace * kRunSpeed, kRunSpeed);
}

TEST(Swimming, APlayerCrossesARiverAfloatAndWalksOut) {
  World world = On("Meadows");
  world.Join(1, {.name = "alice", .x = kEastBank, .z = kRiverZ});
  world.SetInput(1, -1.0f, 0.0f, true);
  const Terrain& terrain = world.terrain();
  int swum = 0;
  for (int tick = 0; tick < 300; ++tick) {
    world.Step(kTick);
    const Position at = At(world.players().at(1));
    EXPECT_EQ(at.height, Coordinate());
    if (terrain.Swims(at)) {
      ++swum;
      EXPECT_FLOAT_EQ(terrain.Level(at), -terrain.shape().liquid.floats);
    }
  }
  EXPECT_GT(swum, 60);
  EXPECT_LT(world.players().at(1).x, kWestBank);
}

TEST(Swimming, DivesToTheBedAndRisesToTheSurface) {
  World world = On("Meadows");
  world.Join(1, {.name = "alice", .x = kMidRiver, .z = kRiverZ});
  const Terrain& terrain = world.terrain();
  const auto level = [&] { return terrain.Level(At(world.players().at(1))); };
  const float bed = terrain.Height(kMidRiver, kRiverZ);
  const float afloat = -terrain.shape().liquid.floats;
  EXPECT_FLOAT_EQ(level(), afloat);

  world.SetInput(1, 0.0f, 0.0f, false, false, -1.0f);
  world.Step(kTick);
  EXPECT_NEAR(level(), afloat - terrain.shape().liquid.dive * kSeconds, 0.006f);
  Pass(world, 5.0f);
  EXPECT_NEAR(level(), bed, 0.006f);

  world.SetInput(1, 0.0f, 0.0f, false, false, 1.0f);
  world.Step(kTick);
  EXPECT_NEAR(level(), bed + terrain.shape().liquid.rise * kSeconds, 0.011f);
  Pass(world, 5.0f);
  EXPECT_FLOAT_EQ(level(), afloat);
}

TEST(Swimming, FloatsUpWithoutInput) {
  World world = On("Meadows");
  world.Join(1, {.name = "alice", .x = kMidRiver, .z = kRiverZ});
  world.SetInput(1, 0.0f, 0.0f, false, false, -1.0f);
  Pass(world, 5.0f);
  const Coordinate bed = world.players().at(1).height;
  world.SetInput(1, 0.0f, 0.0f, false);
  Pass(world, 1.0f);
  EXPECT_NEAR(world.players().at(1).height - bed,
              world.terrain().shape().liquid.buoyancy, 0.02f);
  Pass(world, 5.0f);
  EXPECT_EQ(world.players().at(1).height, Coordinate());
}

TEST(Swimming, AModifiedClientDivesNoFasterAndNoDeeper) {
  World world = On("Meadows");
  world.Join(1, {.name = "alice", .x = kMidRiver, .z = kRiverZ});
  world.Join(2, {.name = "bob", .x = kEastBank, .z = kRiverZ});
  world.SetInput(1, 0.0f, 0.0f, false, false, -1000.0f);
  world.SetInput(2, 0.0f, 0.0f, false, false, 1000.0f);
  world.Step(kTick);
  EXPECT_NEAR(world.players().at(1).height.metres(),
              -world.terrain().shape().liquid.dive * kSeconds, 0.006f);
  world.SetInput(1, 0.0f, 0.0f, false, false, NAN);
  EXPECT_EQ(world.players().at(1).input_rise, -1.0f);
  Pass(world, 10.0f);
  EXPECT_NEAR(world.terrain().Level(At(world.players().at(1))),
              world.terrain().Height(kMidRiver, kRiverZ), 0.006f);
  EXPECT_EQ(world.players().at(2).height, Coordinate());
}

TEST(Swimming, TheBedLiftsADiverWhoSwimsAshore) {
  World world = On("Meadows");
  world.Join(1, {.name = "alice", .x = kMidRiver, .z = kRiverZ});
  world.SetInput(1, 0.0f, 0.0f, false, false, -1.0f);
  Pass(world, 4.0f);
  world.SetInput(1, 1.0f, 0.0f, true, false, -1.0f);
  const Terrain& terrain = world.terrain();
  for (int tick = 0; tick < 200; ++tick) {
    world.Step(kTick);
    const Position at = At(world.players().at(1));
    ASSERT_GE(terrain.Level(at), terrain.Height(at) - 0.006f);
    ASSERT_LE(at.height, Coordinate());
  }
  EXPECT_GT(world.players().at(1).x, kEastBank);
  EXPECT_EQ(world.players().at(1).height, Coordinate());
}

TEST(Swimming, TheCurrentHoldsASwimmerInsideTheEdge) {
  for (const auto& [x, z] :
       {std::pair{-1.0f, 0.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}}) {
    World world = On("Meadows");
    const Terrain& terrain = world.terrain();
    const float from = terrain.edge() - terrain.shape().liquid.current_from;
    world.Join(1, {.name = "alice", .x = from * x, .z = from * z});
    ASSERT_TRUE(terrain.Swims(At(world.players().at(1))));
    world.SetInput(1, x, z, true);
    Pass(world, 120.0f);
    const auto out = [&] {
      const Player& player = world.players().at(1);
      return std::max(std::abs(player.x.metres()), std::abs(player.z.metres()));
    };
    EXPECT_GT(out(), from + 10.0f);
    EXPECT_LT(out(), terrain.edge() - 5.0f);
    world.SetInput(1, 0.0f, 0.0f, false);
    Pass(world, 1.0f);
    EXPECT_EQ(world.players().at(1).motion, Motion::kIdle);
    Pass(world, 120.0f);
    EXPECT_LT(out(), from + 2.0f);
  }
}

TEST(Swimming, AFasterPlayerDoesntGetThroughTheCurrent) {
  const Terrain& terrain = Named("Meadows").terrain;
  Position at{.x = -220.0f, .z = 0.0f};
  for (int tick = 0; tick < 4000; ++tick) {
    WalkAlong(terrain, at, -1.0f, 0.0f, true, kSeconds, nullptr,
              {.walk = 5.0f, .run = 12.0f});
  }
  EXPECT_LT(std::abs(at.x.metres()), terrain.edge() - 5.0f);
}

TEST(Swimming, APlayerWhoLoggedOutInTheWaterFloatsThere) {
  World world = On("Meadows");
  world.Join(1, {.name = "alice", .x = kMidRiver, .z = kRiverZ});
  world.Join(2, {.name = "bob", .x = -220.0f, .z = 3.0f});
  EXPECT_EQ(world.players().at(1).x, Coordinate(kMidRiver));
  EXPECT_EQ(world.players().at(2).x, Coordinate(-220.0f));
  EXPECT_TRUE(world.terrain().Swims(At(world.players().at(2))));
}

TEST(Swimming, APlayerWhoLoggedOutWadingStandsThere) {
  World world = On("Meadows");
  const Position at{.x = -44.5f, .z = kRiverZ};
  ASSERT_GT(world.terrain().Depth(at), world.terrain().shape().wading);
  world.Join(1, {.name = "alice", .x = at.x, .z = at.z});
  EXPECT_EQ(world.players().at(1).x, at.x);
}

TEST(Swimming, AHeightFromAnotherLandDoesntComeAlong) {
  World world = On("Meadows");
  world.Join(1, {.name = "alice", .height = -3.0f});
  world.Join(2,
             {.name = "bob", .x = kMidRiver, .z = kRiverZ, .height = -30.0f});
  EXPECT_EQ(world.players().at(1).height, Coordinate());
  EXPECT_NEAR(world.terrain().Level(At(world.players().at(2))),
              world.terrain().Height(kMidRiver, kRiverZ), 0.002f);
}

TEST(Swimming, RefusesAnAttackAndASkill) {
  World world = On("Meadows");
  world.Join(1, {.name = "alice", .x = kMidRiver, .z = kRiverZ});
  const std::string no = "You can't, while you're swimming.";
  for (int tick = 0; tick < 5; ++tick) {
    world.SetInput(1, 0.0f, 0.0f, false, true);
    world.Step(kTick);
  }
  EXPECT_EQ(Texts(world), std::vector<std::string>{no});
  world.UseSkill(1, testing::kStrike);
  world.Step(kTick);
  EXPECT_EQ(Texts(world), std::vector<std::string>{no});
  EXPECT_NE(world.players().at(1).motion, Motion::kSkill);
}

TEST(Swimming, RefusesAnEmoteACraftACastAndARide) {
  const auto content =
      std::make_shared<const Content>(*ReadContent(NANOMMO_CONTENT));
  const Island& meadows = Named("Meadows");
  World world(1, meadows.terrain, content, meadows.paths);
  world.Join(1, {.name = "alice", .x = kMidRiver, .z = kRiverZ});
  ASSERT_TRUE(world.GiveItem(1, "Chestnut Horse", 1).ok());
  uint32_t slot = 0;
  while (!world.bags().Move(1, InBag(slot), Worn(items::SLOT_MOUNT), 0).ok()) {
    ASSERT_LT(++slot, kBagSlots);
  }
  const std::string no = "You can't, while you're swimming.";
  EXPECT_EQ(world.Emote(1, content->emotes.begin()->first).status().message(),
            no);
  EXPECT_EQ(
      world.professions().Craft(1, content->recipes.begin()->first).message(),
      no);
  EXPECT_EQ(world.professions()
                .Cast(1, {.x = kMidRiver + 1.0f, .z = kRiverZ})
                .message(),
            no);
  EXPECT_EQ(world.Ride(1).message(), "You can't ride here.");
}

TEST(Swimming, FightsWhereItCanStand) {
  World world = On("Meadows");
  const Terrain& terrain = world.terrain();
  float x = kEastBank;
  while (terrain.Depth({.x = x - 0.1f, .z = kRiverZ}) < 1.1f) {
    x -= 0.1f;
  }
  world.Join(1, {.name = "alice", .x = x, .z = kRiverZ});
  ASSERT_FALSE(terrain.Swims(At(world.players().at(1))));
  const uint32_t skeleton = AddSkeleton(world, kEastBank, false);
  Pass(world, 5.0f);
  EXPECT_LT(world.players().at(1).health, MaxHealthOf(world.players().at(1)));
  world.Pick(1, skeleton);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  world.Step(kTick);
  EXPECT_EQ(world.players().at(1).motion, Motion::kSkill);
  EXPECT_EQ(world.players().at(1).x, Coordinate(x));
  EXPECT_TRUE(Texts(world).empty());
}

TEST(Swimming, AnEmoteEndsInDeepWater) {
  World world = On("Meadows");
  world.Join(1, {.name = "alice", .x = kMidRiver, .z = kRiverZ, .emote = 3});
  world.Step(kTick);
  EXPECT_EQ(world.players().at(1).emote, 0u);
}

TEST(Swimming, AMonsterStopsWhereAPlayerCanStandAndGivesUpOnASwimmer) {
  World world = On("Meadows");
  const uint32_t skeleton = AddSkeleton(world, kEastBank, false);
  world.Join(1, {.name = "alice", .x = kMidRiver, .z = kRiverZ, .health = 100});
  const Terrain& terrain = world.terrain();
  for (int tick = 0; tick < 200; ++tick) {
    world.Step(kTick);
    const Monster& monster = world.monsters().at(skeleton);
    ASSERT_EQ(monster.prey, 0u);
    ASSERT_FALSE(terrain.Swims(At(monster)));
  }
  EXPECT_EQ(world.players().at(1).health, 100);
}

TEST(Swimming, AMonsterWithSwimsFollows) {
  World world = On("Meadows");
  const uint32_t skeleton = AddSkeleton(world, kEastBank, true);
  world.Join(1, {.name = "alice", .x = kMidRiver, .z = kRiverZ, .health = 100});
  Pass(world, 10.0f);
  EXPECT_TRUE(world.terrain().Swims(At(world.monsters().at(skeleton))));
  EXPECT_LT(world.players().at(1).health, 100);
}

TEST(Swimming, AMonsterHitFromTheWaterHealsAtHomeOutOfHarm) {
  World world = On("Meadows");
  const uint32_t skeleton = AddSkeleton(world, kEastBank + 8.0f, false);
  const Terrain& terrain = world.terrain();
  float shore = kEastBank;
  while (!terrain.Swims({.x = shore, .z = kRiverZ})) {
    shore -= 0.1f;
  }
  world.Join(1, {.name = "alice", .x = shore + 1.0f, .z = kRiverZ});
  for (int tick = 0; tick < 400 && world.monsters().at(skeleton).health == 50;
       ++tick) {
    world.Pick(1, skeleton);
    world.SetInput(1, 0.0f, 0.0f, false, true);
    world.Step(kTick);
  }
  ASSERT_LT(world.monsters().at(skeleton).health, 50);
  world.SetInput(1, -1.0f, 0.0f, true);
  for (int tick = 0; tick < 200 && !terrain.Swims(At(world.players().at(1)));
       ++tick) {
    world.Step(kTick);
  }
  ASSERT_TRUE(terrain.Swims(At(world.players().at(1))));
  world.SetInput(1, 0.0f, 0.0f, false);
  Pass(world, 0.5f);
  EXPECT_EQ(world.monsters().at(skeleton).health, 50);
  EXPECT_TRUE(world.monsters().at(skeleton).threat.empty());
}

TEST(Swimming, ADiverIsOutOfReachFromTheBank) {
  World world = On("Meadows");
  const Terrain& terrain = world.terrain();
  const Position bank{.x = kMidRiver + 1.0f, .z = kRiverZ};
  Position afloat{.x = kMidRiver, .z = kRiverZ};
  Position dived =
      terrain.Clamped({.x = kMidRiver, .z = kRiverZ, .height = -10.0f});
  EXPECT_TRUE(world.Reaches(bank, afloat, 1.5f));
  EXPECT_FALSE(world.Reaches(bank, dived, 1.5f));
  EXPECT_FALSE(world.Reaches(bank, dived, 20.0f));
  EXPECT_TRUE(world.Reaches(dived, dived, 1.5f));
  dived.height = -0.5f;
  EXPECT_TRUE(world.Reaches(bank, dived, 1.5f));
  EXPECT_FALSE(world.Reaches(bank, dived, 1.1f));
}

TEST(Swimming, WhatADiverDropsFloatsUpToASwimmer) {
  World world = On("Meadows");
  Player diver{.name = "alice", .x = kMidRiver, .z = kRiverZ};
  items::Stack sword;
  sword.set_item(1);
  sword.set_count(1);
  diver.inventory.Add(testing::Sword(), sword);
  world.Join(1, diver);
  world.SetInput(1, 0.0f, 0.0f, false, false, -1.0f);
  Pass(world, 2.0f);
  const Player& alice = world.players().at(1);
  ASSERT_LT(alice.height.metres(), -1.1f);

  ASSERT_TRUE(world.bags().Drop(1, InBag(0)).ok());
  const auto& [drop, dropped] = *world.bags().drops().all().begin();
  const uint32_t id = drop;
  EXPECT_EQ(dropped.at.height, Coordinate());
  EXPECT_FALSE(world.bags().PickUp(1, id).ok());
  world.SetInput(1, 0.0f, 0.0f, false, false, 1.0f);
  Pass(world, 3.0f);
  EXPECT_TRUE(world.bags().PickUp(1, id).ok());
}

struct Burnt {
  float died = 0.0f;
  int first = 0;
};

Burnt InLava(float rise) {
  World world = On("Ashlands");
  world.Join(1, {.name = "alice", .x = kLavaX, .z = kInLavaZ});
  EXPECT_TRUE(world.terrain().Swims(At(world.players().at(1))));
  const int full = MaxHealthOf(world.players().at(1));
  Burnt burnt;
  for (int tick = 1; tick <= 400; ++tick) {
    world.SetInput(1, 0.0f, 0.0f, false, false, rise);
    world.Step(kTick);
    if (tick == 1) {
      burnt.first = full - world.players().at(1).health;
    }
    if (world.players().at(1).motion == Motion::kDead) {
      burnt.died = static_cast<float>(tick) * kSeconds;
      break;
    }
  }
  for (const Event& event : world.TakeEvents()) {
    EXPECT_EQ(event.monster, 0u);
  }
  return burnt;
}

TEST(Swimming, LavaKillsInAboutNineSecondsAndADiverSooner) {
  const Burnt afloat = InLava(0.0f);
  EXPECT_GT(afloat.first, 0);
  EXPECT_GE(afloat.died, 7.5f);
  EXPECT_LE(afloat.died, 10.0f);
  const Burnt dived = InLava(-1.0f);
  EXPECT_GT(dived.died, 2.0f);
  EXPECT_LT(dived.died, afloat.died - 2.0f);
}

TEST(Swimming, LavaBurnsFromTheShoreAndForAFewSecondsAfter) {
  World world = On("Ashlands");
  world.Join(1, {.name = "alice", .x = kLavaX, .z = kShoreZ});
  const Terrain& terrain = world.terrain();
  world.SetInput(1, 0.0f, 1.0f, false);
  int tick = 0;
  while (terrain.Depth(At(world.players().at(1))) == 0.0f && ++tick < 100) {
    EXPECT_EQ(world.players().at(1).burning.count(), 0);
    world.Step(kTick);
  }
  world.Step(kTick);
  EXPECT_GT(world.players().at(1).burning.count(), 0);
  world.SetInput(1, 0.0f, -1.0f, true);
  Pass(world, 1.0f);
  ASSERT_EQ(terrain.Depth(At(world.players().at(1))), 0.0f);
  EXPECT_GT(world.players().at(1).burning.count(), 0);
  Pass(world, terrain.shape().liquid.burn_lasts);
  EXPECT_EQ(world.players().at(1).burning.count(), 0);
  const int left = world.players().at(1).health;
  EXPECT_GT(left, 0);
  Pass(world, 3.0f);
  EXPECT_EQ(world.players().at(1).health, left);
}

TEST(Swimming, LavaIsSlowerThanWater) {
  const Position river{.x = kMidRiver, .z = kRiverZ};
  const Position lava{.x = kLavaX, .z = kInLavaZ};
  EXPECT_LT(Metres(kRunSpeed, Named("Ashlands").terrain, lava, true),
            0.6f * Metres(kRunSpeed, Named("Meadows").terrain, river, true));
}

TEST(Swimming, ADeadSwimmerRisesAndRespawnsOnLand) {
  World world = On("Ashlands");
  world.Join(1, {.name = "alice",
                 .x = kLavaX,
                 .z = kInLavaZ,
                 .height = -2.0f,
                 .health = 1});
  world.Step(kTick);
  ASSERT_EQ(world.players().at(1).motion, Motion::kDead);
  Pass(world, 10.0f);
  EXPECT_EQ(world.players().at(1).height, Coordinate());
  world.Respawn(1);
  EXPECT_NE(world.players().at(1).motion, Motion::kDead);
  EXPECT_TRUE(world.terrain().Walkable(At(world.players().at(1))));
}

TEST(Swimming, ClickingAcrossTheRiverSwimsAndClickingALavaShoreDoesnt) {
  World meadows = On("Meadows");
  meadows.Join(1, {.name = "alice", .x = 22.0f, .z = 106.0f});
  meadows.WalkTo(1, {.x = 42.0f, .z = 106.0f});
  int swum = 0;
  for (int tick = 0; tick < 600; ++tick) {
    meadows.Step(kTick);
    swum += meadows.terrain().Swims(At(meadows.players().at(1))) ? 1 : 0;
  }
  EXPECT_GT(swum, 20);
  EXPECT_NEAR(meadows.players().at(1).x.metres(), 42.0f, 0.5f);

  World ashlands = On("Ashlands");
  ashlands.Join(1, {.name = "alice", .x = kLavaX, .z = kShoreZ});
  ashlands.WalkTo(1, {.x = kLavaX, .z = kInLavaZ});
  Pass(ashlands, 5.0f);
  EXPECT_EQ(ashlands.players().at(1).z, Coordinate(kShoreZ));
}

TEST(Swimming, TeleportsIntoWaterFloatAndIntoLavaAreRefused) {
  World meadows = On("Meadows");
  meadows.Join(1, {.name = "alice"});
  EXPECT_TRUE(meadows.Teleport(1, {.x = kMidRiver, .z = kRiverZ}).ok());
  EXPECT_TRUE(meadows.terrain().Swims(At(meadows.players().at(1))));
  World ashlands = On("Ashlands");
  ashlands.Join(1, {.name = "alice"});
  EXPECT_FALSE(ashlands.Teleport(1, {.x = kLavaX, .z = kInLavaZ}).ok());
}

TEST(Swimming, GoesUnderABridgeWhileOthersWalkOverIt) {
  const Terrain& castle = Named("Candlemere").terrain;
  const float z = -58.0f;
  World world = On("Candlemere");
  world.Join(1, {.name = "alice", .x = 8.0f, .z = z});
  world.Join(2, {.name = "bob", .x = 0.0f, .z = z, .storey = 1});
  ASSERT_TRUE(castle.Swims(At(world.players().at(1))));
  ASSERT_EQ(world.players().at(2).storey, 1);
  world.SetInput(1, -1.0f, 0.0f, true, false, 1.0f);
  bool under = false;
  for (int tick = 0; tick < 200; ++tick) {
    world.Step(kTick);
    const Position at = At(world.players().at(1));
    ASSERT_EQ(at.storey, 0);
    ASSERT_LE(castle.Level(at), 0.0f);
    if (std::abs(at.x.metres()) < 1.0f) {
      under = true;
      EXPECT_FALSE(world.Reaches(At(world.players().at(2)), at, 30.0f));
    }
  }
  EXPECT_TRUE(under);
  EXPECT_LT(world.players().at(1).x, -8.0f);
  EXPECT_EQ(world.players().at(2).storey, 1);
}

TEST(Swimming, PassesUnderAFootbridgeAtTheSpotSomebodyWalksOver) {
  const Terrain& meadows = Named("Meadows").terrain;
  for (const Bridge& bridge : meadows.bridges()) {
    ASSERT_GE(bridge.piles.size(), 2u);
    const std::size_t middle = bridge.piles.size() / 2;
    const float along =
        (bridge.piles[middle - 1] + bridge.piles[middle]) / 2.0f;
    const auto [x, z] = bridge.At(along, 0.0f);
    const auto goes = [&, x = x, z = z](Position at, Place to) {
      float closest = 10.0f;
      Position there;
      for (int tick = 0; tick < 400; ++tick) {
        const float dx = to.x - at.x.metres();
        const float dz = to.z - at.z.metres();
        const float left = std::hypot(dx, dz);
        if (left < 0.2f) {
          break;
        }
        WalkAlong(meadows, at, dx / left, dz / left, true, kSeconds);
        RoundOff(meadows, at);
        const float away = std::hypot(at.x.metres() - x, at.z.metres() - z);
        if (away < closest) {
          closest = away;
          there = at;
        }
      }
      EXPECT_LT(std::hypot(at.x.metres() - to.x, at.z.metres() - to.z), 0.2f);
      EXPECT_LT(closest, 0.2f);
      return there;
    };
    const auto place = [&](float gone, float across) {
      const auto [to_x, to_z] = bridge.At(gone, across);
      return Place{.x = to_x, .z = to_z};
    };
    const Place left = place(along, -4.0f);
    const Position under = goes({.x = left.x, .z = left.z}, place(along, 4.0f));
    const Place start = place(-1.5f, 0.0f);
    const Position over =
        goes({.x = start.x, .z = start.z}, place(bridge.length() + 1.5f, 0.0f));
    EXPECT_EQ(under.storey, 0);
    EXPECT_EQ(over.storey, Bridge::kStorey);
    EXPECT_GT(meadows.Level(over) - meadows.Level(under), 1.9f);
    EXPECT_FALSE(meadows.Meets(under, over));
  }
}

TEST(Swimming, ADiverWhoRisesBelowAFootbridgeStaysBelow) {
  const Terrain& meadows = Named("Meadows").terrain;
  const Bridge& bridge = meadows.bridges().back();
  const std::size_t middle = bridge.piles.size() / 2;
  const float along = (bridge.piles[middle - 1] + bridge.piles[middle]) / 2.0f;
  for (const float drift : {0.0f, 0.4f}) {
    const auto [x, z] = bridge.At(along, -0.8f);
    const auto [to_x, to_z] = bridge.At(along, 0.2f);
    Position at{.x = x, .z = z, .height = -1.0f};
    ASSERT_TRUE(meadows.Swims(at));
    ASSERT_LT(meadows.Clamped(at).height, Coordinate(-0.8f));
    for (int tick = 0; tick < 100; ++tick) {
      const bool under = bridge.Away(at.x.metres(), at.z.metres(), 0.0f) == 0;
      WalkAlong(meadows, at, under ? drift * (to_x - x) : 0.0f,
                under ? drift * (to_z - z) : 0.0f, false, kSeconds, nullptr, {},
                1.0f);
      RoundOff(meadows, at);
      ASSERT_EQ(at.storey, 0) << tick;
      ASSERT_LE(meadows.Level(at), -meadows.shape().liquid.floats + 0.01f);
    }
    EXPECT_EQ(at.height, Coordinate());
    EXPECT_TRUE(meadows.Swims(at));
  }
}

TEST(Swimming, ABridgesPiersAreInTheWay) {
  const Terrain& castle = Named("Candlemere").terrain;
  Position at{.x = 8.0f, .z = -62.8f};
  ASSERT_TRUE(castle.Swims(at));
  for (int tick = 0; tick < 200; ++tick) {
    WalkAlong(castle, at, -1.0f, 0.0f, true, kSeconds);
    RoundOff(castle, at);
  }
  EXPECT_GT(at.x, 4.0f);
}

TEST(Swimming, TheMoatDoesntLeadIntoTheCastle) {
  const Terrain& castle = Named("Candlemere").terrain;
  std::mt19937 random(3);
  std::uniform_real_distribution<float> unit(-1.0f, 1.0f);
  for (int walk = 0; walk < 40; ++walk) {
    Position at{.x = 8.0f, .z = -60.0f};
    float x = unit(random);
    for (int tick = 0; tick < 1200; ++tick) {
      if (tick % 60 == 0) {
        x = unit(random);
      }
      WalkAlong(castle, at, x, -1.0f, true, kSeconds);
      RoundOff(castle, at);
      ASSERT_LT(castle.Level(at), 1.0f) << at.x << ", " << at.z;
    }
  }
}

}  // namespace
}  // namespace nanommo
