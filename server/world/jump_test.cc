#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/monsters.h"
#include "common/content/skills.h"
#include "common/content/world.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"
#include "common/terrain/lands.h"
#include "common/terrain/sky_islands.h"
#include "common/terrain/terrain.h"
#include "server/testing/test_content.h"
#include "server/world/inputs.h"
#include "server/world/monsters.h"
#include "server/world/world.h"

namespace {

constexpr std::chrono::milliseconds kTick(50);

nanommo::Terrain Jumpable() {
  nanommo::IslandShape shape;
  shape.jump = {.height = 1.15f,
                .rising = 16.0f,
                .falling = 21.6f,
                .let_go = 3.0f,
                .fastest_fall = 18.0f,
                .steering = 12.0f,
                .coasting = 3.0f,
                .early = 0.12f,
                .late = 0.1f};
  return nanommo::Terrain(1, shape);
}

nanommo::monsters::Kind Sweeper(float low) {
  auto kinds = nanommo::ParseMonsters(R"pb(
    kinds {
      id: 1
      name: "Sweeper"
      level: 1
      max_health: 100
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
  )pb");
  nanommo::monsters::Kind kind = kinds->kinds.at(1);
  kind.mutable_skills(0)->set_low(low);
  return kind;
}

nanommo::SkillTable Skills() {
  return *nanommo::ParseSkills(R"pb(
    attack: 1
    skills {
      id: 1
      name: "Swing"
      level: 1
      effect { cast_ms: 100 hit_ms: 50 reach: 3 damage: 10 weapon: true }
    }
    skills {
      id: 2
      name: "Smite"
      level: 1
      effect { cast_ms: 400 hit_ms: 200 reach: 10 damage: 10 }
    }
  )pb");
}

struct Fight {
  int press = 0;
  int late = 0;
  std::optional<int> silent_from;
  float low = 0.5f;
  bool counts_seen = true;
};

struct Outcome {
  int lost = 0;
  int struck = -1;
  int blow = -1;
  float highest = 0.0f;
};

Outcome Fought(const Fight& fight) {
  nanommo::World world(1, Jumpable(),
                       nanommo::testing::With(nanommo::testing::Sword()));
  world.Join(1, {.name = "alice", .x = 3.0f});
  const uint32_t id =
      world.Spawn(nanommo::MonsterOf(Sweeper(fight.low), 0.0f, 0.0f));
  const int full = world.players().at(1).health;
  world.SetInput(1, 0.0f, 0.0f, false);
  Outcome outcome;
  int cast = -1;
  for (int tick = 0; tick < 60; ++tick) {
    if (cast < 0 && world.monsters().at(id).motion == nanommo::Motion::kSkill) {
      cast = tick;
    }
    const int shown = tick - fight.late;
    const bool pressed = cast >= 0 && shown >= cast + fight.press;
    if (!fight.silent_from || cast < 0 || tick < cast + *fight.silent_from) {
      world.SetInput(1, 0.0f, 0.0f, false, false, 0.0f, pressed ? 1 : 0,
                     pressed);
      if (fight.counts_seen) {
        world.SetSaw(1, fight.late * kTick);
      }
    }
    world.Step(kTick);
    const nanommo::Player& player = world.players().at(1);
    outcome.highest =
        std::max(outcome.highest, nanommo::At(player).height.metres());
    if (outcome.blow < 0 && cast >= 0 &&
        world.monsters().at(id).motion != nanommo::Motion::kSkill) {
      outcome.blow = tick - cast;
    }
    if (outcome.struck < 0 && player.health < full) {
      outcome.struck = tick - cast;
      outcome.lost = full - player.health;
    }
  }
  return outcome;
}

}  // namespace

TEST(Jump, ClearsALowBlowInTheAir) {
  const Outcome hit = Fought({.press = 1000});
  ASSERT_GT(hit.lost, 0);
  EXPECT_EQ(hit.highest, 0.0f);

  EXPECT_EQ(Fought({.press = hit.struck - 5}).lost, 0);
  EXPECT_EQ(Fought({.press = hit.struck - 5, .low = 0.0f}).lost, hit.lost);
  EXPECT_EQ(Fought({.press = 0}).lost, hit.lost);
  EXPECT_EQ(Fought({.press = hit.struck}).lost, hit.lost);
}

TEST(Jump, IsJudgedByWhatThePlayerSaw) {
  const int struck = Fought({.press = 1000}).struck;
  for (const int late : {1, 2, 3}) {
    EXPECT_EQ(Fought({.press = struck - 5, .late = late}).lost, 0) << late;
    EXPECT_GT(Fought({.press = struck, .late = late}).lost, 0) << late;
  }
}

TEST(Jump, LandsABlowOnASilentPlayerAfterTheLongestWait) {
  const int struck = Fought({.press = 1000}).struck;
  const Outcome silent =
      Fought({.press = struck - 5, .silent_from = struck - 4});
  EXPECT_GT(silent.lost, 0);
  EXPECT_GT(silent.highest, 0.0f);
  EXPECT_GT(silent.struck, struck);
  EXPECT_LE(silent.struck, struck + 5);
}

TEST(Jump, WaitsForTheLandingWithASkill) {
  nanommo::World world(
      1, Jumpable(),
      nanommo::testing::With(nanommo::testing::Sword(), Skills()));
  world.Join(1, {.name = "alice", .skills = {2}});
  const uint32_t id =
      world.Spawn(nanommo::MonsterOf(Sweeper(0.0f), 4.0f, 0.0f));
  world.SetInput(1, 0.0f, 0.0f, false);
  world.Step(kTick);
  world.SetInput(1, 0.0f, 0.0f, false, false, 0.0f, 1, true);
  world.Step(kTick);
  ASSERT_TRUE(world.InTheAir(1));
  world.Pick(1, id);
  world.UseSkill(1, 2);
  int ticks = 0;
  while (world.InTheAir(1) && ticks < 40) {
    EXPECT_NE(world.players().at(1).motion, nanommo::Motion::kSkill);
    world.Step(kTick);
    ++ticks;
  }
  EXPECT_GT(ticks, 5);
  world.Step(kTick);
  EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kSkill);

  world.SetInput(1, 0.0f, 0.0f, false, false, 0.0f, 2, true);
  world.Step(kTick);
  EXPECT_FALSE(world.InTheAir(1));
}

TEST(Jump, LeavesTheDeadOnTheGround) {
  nanommo::World world(1, Jumpable(),
                       nanommo::testing::With(nanommo::testing::Sword()));
  world.Join(1, {.name = "alice", .x = 3.0f, .health = 1});
  world.Spawn(nanommo::MonsterOf(Sweeper(0.0f), 0.0f, 0.0f));
  world.SetInput(1, 0.0f, 0.0f, false);
  for (int tick = 0;
       tick < 100 && world.players().at(1).motion != nanommo::Motion::kDead;
       ++tick) {
    world.Step(kTick);
  }
  ASSERT_EQ(world.players().at(1).motion, nanommo::Motion::kDead);
  world.SetInput(1, 0.0f, 0.0f, false, false, 0.0f, 1, true);
  world.Step(kTick);
  world.Step(kTick);
  EXPECT_FALSE(world.InTheAir(1));
}

TEST(Jump, KeepsAPlayerOnABoulderInReachOfMonsters) {
  const auto content = nanommo::ReadContent(NANOMMO_CONTENT);
  ASSERT_TRUE(content.ok());
  const auto shared = std::make_shared<const nanommo::Content>(*content);
  const nanommo::Terrain meadows(1 + nanommo::Lands()[0].seed,
                                 nanommo::ShapeOf(content->world, 0));
  const nanommo::monsters::Kind& kind = content->monsters.kinds.at(1);
  ASSERT_LT(kind.fight().reach(), 1.3f);
  int boulders = 0;
  for (const nanommo::Rock& rock : meadows.rocks()) {
    const float level = meadows.Height(rock.x, rock.z) + 1.15f;
    const auto room = meadows.RoomAt(0, rock.x, rock.z, level);
    if (rock.size < 3.4f || !room || room->under <= room->rest) {
      continue;
    }
    for (int side = 0; side < 4; ++side) {
      const float turn = static_cast<float>(side) * 1.57f;
      const float x = rock.x + 2.8f * std::sin(turn);
      const float z = rock.z + 2.8f * std::cos(turn);
      if (!meadows.Walkable(x, z)) {
        continue;
      }
      nanommo::World world(1, meadows, shared);
      world.Join(1, {.name = "alice",
                     .x = rock.x,
                     .z = rock.z,
                     .height = room->under - room->rest});
      const int full = world.players().at(1).health;
      world.Spawn(nanommo::MonsterOf(kind, x, z));
      for (int tick = 0; tick < 200 && world.players().at(1).health == full;
           ++tick) {
        world.Step(kTick);
      }
      EXPECT_GT(nanommo::At(world.players().at(1)).height,
                nanommo::Coordinate(0.1f));
      EXPECT_LT(world.players().at(1).health, full)
          << rock.x << " " << rock.z << " " << side;
      ++boulders;
    }
  }
  EXPECT_GT(boulders, 8);
}

TEST(Jump, HangsForAFewTicksWithoutInput) {
  nanommo::World world(1, Jumpable(),
                       nanommo::testing::With(nanommo::testing::Sword()));
  world.Join(1, {.name = "alice"});
  nanommo::Inputs inputs;
  uint32_t sequence = 0;
  const auto tick = [&](bool sends, uint32_t jumps) {
    if (sends) {
      nanommo::protocol::Input input;
      input.set_sequence(++sequence);
      input.set_jumps(jumps);
      input.set_jump(jumps > 0);
      inputs.Take(world, 1, input);
    }
    inputs.Apply([&world](uint32_t) { return &world; });
    world.Step(kTick);
    return nanommo::At(world.players().at(1)).height;
  };
  tick(true, 0);
  tick(true, 1);
  const nanommo::Coordinate high = tick(true, 1);
  EXPECT_GT(high.metres(), 0.3f);
  for (int dry = 0; dry < 3; ++dry) {
    EXPECT_EQ(tick(false, 0), high);
  }
  EXPECT_GT(tick(true, 1), high);
  for (int dry = 0; dry < 30; ++dry) {
    tick(false, 0);
  }
  EXPECT_FALSE(world.InTheAir(1));
}

TEST(Jump, SurvivesAFallFromAFloatingIsland) {
  nanommo::IslandShape shape = Jumpable().shape();
  shape.sky_islands = {{.x = 30.0f,
                        .z = 20.0f,
                        .height = 110.0f,
                        .across = 24.0f,
                        .deep = 15.0f,
                        .seed = 4}};
  nanommo::World world(1, nanommo::Terrain(1, shape),
                       nanommo::testing::With(nanommo::testing::Sword()));
  world.Join(1, {.name = "alice",
                 .x = 30.0f,
                 .z = 20.0f,
                 .storey = nanommo::SkyIslands::kStorey});
  const nanommo::Player& player = world.players().at(1);
  const int full = player.health;
  int fell = 0;
  for (int tick = 0; tick < 400 && (fell == 0 || world.InTheAir(1)); ++tick) {
    world.SetInput(1, -1.0f, 0.0f, true);
    world.Step(kTick);
    fell += world.InTheAir(1) ? 1 : 0;
  }
  EXPECT_GT(fell, 80);
  EXPECT_FALSE(world.InTheAir(1));
  EXPECT_EQ(player.storey, 0);
  EXPECT_EQ(player.health, full);
  EXPECT_NE(player.motion, nanommo::Motion::kDead);
}
