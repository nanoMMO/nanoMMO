#include "server/world/dash.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <numbers>
#include <random>
#include <string>
#include <tuple>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/monsters.h"
#include "common/content/skills.h"
#include "common/content/world.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/lands.h"
#include "common/terrain/sky_islands.h"
#include "common/terrain/terrain.h"
#include "server/testing/test_content.h"
#include "server/world/air.h"
#include "server/world/inputs.h"
#include "server/world/monsters.h"
#include "server/world/walking.h"
#include "server/world/world.h"

namespace nanommo {
namespace {

constexpr float kTick = 0.05f;
constexpr std::chrono::milliseconds kTickTime(50);
constexpr float kPi = std::numbers::pi_v<float>;

const Terrain& Named(const std::string& name) {
  static auto* const kLands = new std::map<std::string, Terrain>();
  if (const auto found = kLands->find(name); found != kLands->end()) {
    return found->second;
  }
  const int land = LandNamed(name);
  return kLands
      ->emplace(name, Terrain(1 + Lands()[land].seed,
                              ShapeOf(*ReadWorld(NANOMMO_CONTENT), land)))
      .first->second;
}

class Dasher {
 public:
  Dasher(const Terrain& terrain, Position at) : terrain_(terrain), at_(at) {}

  void Tick(float seconds = kTick) {
    CoolDown(air_.dash, seconds);
    Move(terrain_, at_, air_, keys, seconds, nullptr, pace);
  }

  void Press(float yaw) {
    ++keys.dashes;
    keys.dash_yaw = yaw;
  }

  Position& at() { return at_; }
  const Air& air() const { return air_; }
  bool dashing() const { return air_.dash.left > 0.0f; }

  Keys keys;
  Pace pace;

 private:
  const Terrain& terrain_;
  Position at_;
  Air air_;
};

float Apart(Position a, Position b) {
  return std::hypot((a.x - b.x), (a.z - b.z));
}

TEST(Dash, HandsOverToTheStandOrTheRun) {
  const Terrain& meadows = Named("Meadows");
  const DashRules& rules = meadows.shape().dash;
  ASSERT_GT(rules.distance, 5.0f);
  for (const float speed : {0.0f, kRunSpeed}) {
    Dasher dasher(meadows, {.x = 0.0f, .z = 0.0f});
    dasher.keys.x = speed > 0.0f ? 1.0f : 0.0f;
    dasher.keys.run = true;
    dasher.Press(kPi / 2.0f);
    constexpr float kPart = 0.01f;
    std::vector<float> speeds;
    float seconds = 0.0f;
    do {
      const Position before = dasher.at();
      dasher.Tick(kPart);
      speeds.push_back(Apart(dasher.at(), before) / kPart);
      seconds += kPart;
    } while (dasher.dashing());
    EXPECT_NEAR(seconds, rules.lasts, kPart);
    EXPECT_NEAR(dasher.at().x.metres(), rules.distance + speed * rules.lasts,
                0.05f);
    EXPECT_NEAR(dasher.at().z.metres(), 0.0f, 0.01f);
    EXPECT_GT(speeds.front(), 40.0f);
    EXPECT_LT(speeds.front(), 47.0f + speed);
    EXPECT_TRUE(std::ranges::is_sorted(speeds, std::greater<>()));
    EXPECT_NEAR(speeds.back(), speed, 2.5f);
    const Position before = dasher.at();
    dasher.Tick();
    EXPECT_NEAR(Apart(dasher.at(), before), speed * kTick, 0.005f);
  }
}

TEST(Dash, WaitsForItsCooldown) {
  const Terrain& meadows = Named("Meadows");
  Dasher dasher(meadows, {.x = 0.0f, .z = 0.0f});
  dasher.Press(0.0f);
  dasher.Tick();
  EXPECT_EQ(dasher.air().dash.count, 1u);
  const int wait =
      static_cast<int>(std::lround(meadows.shape().dash.cooldown / kTick));
  for (int tick = 1; tick < wait; ++tick) {
    dasher.Press(kPi);
    dasher.Tick();
    EXPECT_EQ(dasher.air().dash.count, 1u) << tick;
  }
  dasher.Press(kPi);
  dasher.Tick();
  EXPECT_EQ(dasher.air().dash.count, 2u);
  EXPECT_TRUE(dasher.dashing());
}

TEST(Dash, IsRefusedInDeepWaterOnAMountAndToWhoCantMove) {
  const Terrain& meadows = Named("Meadows");
  const Position river{.x = -53.0f, .z = 20.0f};
  ASSERT_TRUE(meadows.Swims(river));
  Dasher swimmer(meadows, river);
  Dasher rider(meadows, {.x = 0.0f, .z = 0.0f});
  rider.pace.dash = 0.0f;
  Dasher sitter(meadows, {.x = 0.0f, .z = 0.0f});
  sitter.keys.may_jump = false;
  for (Dasher* dasher : {&swimmer, &rider, &sitter}) {
    dasher->Press(0.0f);
    dasher->Tick();
    EXPECT_EQ(dasher->air().dash.count, 0u);
    dasher->pace.dash = 1.0f;
    dasher->keys.may_jump = true;
    dasher->Tick();
    EXPECT_EQ(dasher->air().dash.count, 0u);
  }
}

TEST(Dash, GoesWhereAWalkGoes) {
  std::mt19937 random(3);
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  int stopped = 0;
  int dashes = 0;
  for (const auto& [name, x, z, storey] : {std::tuple{"Meadows", 0.0f, 0.0f, 0},
                                           {"Meadows", -45.0f, 20.0f, 0},
                                           {"Candlemere", 0.0f, -20.0f, 0}}) {
    const Terrain& terrain = Named(name);
    for (int k = 0; k < 1500; ++k) {
      const Position from{.x = x + 60.0f * (unit(random) - 0.5f),
                          .z = z + 60.0f * (unit(random) - 0.5f),
                          .storey = storey};
      if (!terrain.Walkable(from)) {
        continue;
      }
      Dasher dasher(terrain, from);
      const float yaw = 2.0f * kPi * unit(random);
      dasher.Press(yaw);
      while (dasher.air().dash.count == 0 || dasher.dashing()) {
        dasher.Tick();
      }
      ++dashes;
      const Position to = dasher.at();
      EXPECT_TRUE(terrain.Step(to, to.x, to.z, Terrain::kAnyDepth).has_value());
      const float way = Apart(from, to);
      EXPECT_LT(way, terrain.shape().dash.distance + 0.05f);
      stopped += way < 0.8f * terrain.shape().dash.distance ? 1 : 0;
      const float aside =
          (to.x - from.x) * std::cos(yaw) - (to.z - from.z) * std::sin(yaw);
      if (std::abs(aside) > 0.01f) {
        continue;
      }
      Position walker = from;
      for (float at = 0.05f; at < way - 0.05f; at += 0.05f) {
        Walk(terrain, walker, from.x + at * std::sin(yaw),
             from.z + at * std::cos(yaw));
      }
      EXPECT_LT(Apart(walker, to), 0.3f)
          << name << " " << from.x.metres() << " " << from.z.metres() << " "
          << yaw;
    }
  }
  EXPECT_GT(dashes, 1000);
  EXPECT_GT(stopped, 200);
}

TEST(Dash, KeepsItsLevelInAJump) {
  const Terrain& meadows = Named("Meadows");
  Dasher jumper(meadows, {.x = 0.0f, .z = 0.0f});
  Dasher dasher(meadows, {.x = 0.0f, .z = 0.0f});
  for (Dasher* each : {&jumper, &dasher}) {
    each->keys.jumps = 1;
    each->keys.jump = true;
  }
  int ticks = 0;
  do {
    if (ticks == 5) {
      dasher.Press(kPi / 2.0f);
    }
    jumper.Tick();
    dasher.Tick();
    if (InTheAir(meadows, jumper.at(), jumper.air()) &&
        InTheAir(meadows, dasher.at(), dasher.air())) {
      EXPECT_NEAR(meadows.Level(dasher.at()), meadows.Level(jumper.at()),
                  0.01f);
    }
    ++ticks;
  } while (InTheAir(meadows, jumper.at(), jumper.air()) && ticks < 30);
  EXPECT_NEAR(Apart(dasher.at(), jumper.at()), meadows.shape().dash.distance,
              0.1f);
}

TEST(Dash, EndsInDeepWaterAndLeadsOffAFloatingIsland) {
  const Terrain& meadows = Named("Meadows");
  Dasher bather(meadows, {.x = -45.0f, .z = 20.0f});
  ASSERT_FALSE(meadows.Swims(bather.at()));
  for (int k = 0; k < 4 && !meadows.Swims(bather.at()); ++k) {
    bather.Press(-kPi / 2.0f);
    for (int tick = 0; tick < 60; ++tick) {
      bather.Tick();
      if (meadows.Swims(bather.at())) {
        EXPECT_FALSE(bather.dashing());
      }
    }
  }
  EXPECT_TRUE(meadows.Swims(bather.at()));

  IslandShape shape = meadows.shape();
  shape.sky_islands = {{.x = 30.0f,
                        .z = 20.0f,
                        .height = 110.0f,
                        .across = 24.0f,
                        .deep = 15.0f,
                        .seed = 4}};
  const Terrain sky(1, shape);
  Dasher dasher(sky, {.x = 30.0f, .z = 20.0f, .storey = SkyIslands::kStorey});
  const float level = sky.Level(dasher.at());
  int dashes = 0;
  while (!InTheAir(sky, dasher.at(), dasher.air()) && ++dashes < 6) {
    dasher.Press(-kPi / 2.0f);
    for (int tick = 0; tick < 60 && !InTheAir(sky, dasher.at(), dasher.air());
         ++tick) {
      dasher.Tick();
    }
  }
  EXPECT_LT(dashes, 6);
  EXPECT_NEAR(sky.Level(dasher.at()), level, 2.0f);
  for (int tick = 0; tick < 20; ++tick) {
    dasher.Tick();
  }
  EXPECT_LT(sky.Level(dasher.at()), level - 2.0f);
}

Terrain Dashable() {
  IslandShape shape;
  shape.dash = {.distance = 5.1f, .lasts = 0.22f, .cooldown = 3.0f};
  return Terrain(1, shape);
}

monsters::Kind Sweeper() {
  return ParseMonsters(R"pb(
           kinds {
             id: 1
             name: "Sweeper"
             level: 1
             max_health: 10000
             fight { sight: 20 leash: 20 }
             skills {
               id: 1
               name: "Sweep"
               size: 6
               telegraph_ms: 1000
               damage: 30
               cooldown_ms: 100000
               range: 5
             }
           }
         )pb")
      ->kinds.at(1);
}

void Send(World& world, uint32_t dashes, float yaw = kPi / 2.0f,
          bool attack = false) {
  world.SetInput(1, 0.0f, 0.0f, false, attack, 0.0f, 0, false, dashes, yaw);
}

int LostWithADashAt(int tick_of_press) {
  World world(1, Dashable(), testing::With(testing::Sword()));
  world.Join(1, {.name = "alice", .x = 3.0f});
  const uint32_t id = world.Spawn(MonsterOf(Sweeper(), 0.0f, 0.0f));
  const int full = world.players().at(1).health;
  Send(world, 0);
  int cast = -1;
  for (int tick = 0; tick < 60; ++tick) {
    if (cast < 0 && world.monsters().at(id).motion == Motion::kSkill) {
      cast = tick;
    }
    Send(world, cast >= 0 && tick >= cast + tick_of_press ? 1 : 0);
    world.Step(kTickTime);
  }
  EXPECT_GE(cast, 0);
  return full - world.players().at(1).health;
}

TEST(Dash, LeavesTheAreaOfABlowInTimeWithoutImmunity) {
  EXPECT_EQ(LostWithADashAt(0), 0);
  EXPECT_EQ(LostWithADashAt(14), 0);
  EXPECT_GT(LostWithADashAt(19), 0);
  EXPECT_GT(LostWithADashAt(1000), 0);
}

TEST(Dash, CutsTheRestOfASwingAfterItsBlowAndNoOtherSkill) {
  const auto pressed = [](bool swing, int tick_of_press) {
    World world(1, Dashable(),
                testing::With(testing::Sword(), testing::Kick()));
    world.Join(
        1,
        {.name = "alice", .experience = 1000, .skills = {1, testing::kStrike}});
    const uint32_t id = world.Spawn(MonsterOf(Sweeper(), 1.2f, 0.0f));
    const int full = world.monsters().at(id).health;
    Send(world, 0);
    world.Pick(1, id);
    world.UseSkill(1, swing ? testing::kStrike : 1);
    for (int tick = 0; tick < 80; ++tick) {
      Send(world, tick >= tick_of_press ? 1 : 0, -kPi / 2.0f);
      const bool hit = world.monsters().at(id).health < full;
      world.Step(kTickTime);
      if (world.Dashing(1)) {
        EXPECT_TRUE(hit || world.monsters().at(id).health < full);
        return tick;
      }
    }
    return -1;
  };
  const int early = pressed(true, 3);
  EXPECT_GE(early, 17);
  EXPECT_LE(early, 19);
  EXPECT_EQ(pressed(true, 25), 25);
  EXPECT_EQ(pressed(false, 3), -1);
  EXPECT_EQ(pressed(false, 12), -1);
  EXPECT_EQ(pressed(false, 25), 25);
}

TEST(Dash, HoldsForAFewTicksWithoutInput) {
  World world(1, Dashable(), testing::With(testing::Sword()));
  world.Join(1, {.name = "alice"});
  Inputs inputs;
  uint32_t sequence = 0;
  const auto tick = [&](bool sends, uint32_t dashes) {
    if (sends) {
      protocol::Input input;
      input.set_sequence(++sequence);
      input.set_dashes(dashes);
      input.set_dash_yaw(kPi / 2.0f);
      inputs.Take(world, 1, input);
    }
    inputs.Apply([&world](uint32_t) { return &world; });
    world.Step(kTickTime);
    return world.players().at(1).x;
  };
  tick(true, 0);
  const Coordinate first = tick(true, 1);
  EXPECT_GT(first, Coordinate(1.5f));
  EXPECT_EQ(tick(false, 0), first);
  EXPECT_EQ(tick(false, 0), first);
  EXPECT_GT(tick(true, 1), first);
  for (int more = 0; more < 5; ++more) {
    tick(true, 1);
  }
  EXPECT_NEAR(world.players().at(1).x.metres(), 5.1f, 0.05f);
}

}  // namespace
}  // namespace nanommo
