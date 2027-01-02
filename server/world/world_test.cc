#include "server/world/world.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <memory>
#include <numbers>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/world.h"
#include "common/protocol/drops.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"
#include "server/net/shown.h"
#include "server/telemetry/events.h"
#include "server/testing/test_content.h"
#include "server/world/levels.h"
#include "server/world/monsters.h"

namespace {
constexpr std::chrono::milliseconds kTick(50);

void RunOneSecond(nanommo::World& world) {
  for (int tick = 0; tick < 20; ++tick) {
    world.Step(kTick);
  }
}

}  // namespace

TEST(World, JoinsPlayersWhereTheyAre) {
  nanommo::World world;
  world.Join(7, {.name = "alice", .x = 2.0f, .z = -1.0f});

  const nanommo::Player& player = world.players().at(7);
  EXPECT_EQ(player.name, "alice");
  EXPECT_EQ(player.x, 2.0f);
  EXPECT_EQ(player.z, -1.0f);
}

TEST(World, JoinsPlayersWithTheHealthTheyLeftWith) {
  nanommo::World world;
  world.Join(7, {.name = "alice", .experience = 100});
  world.Join(8, {.name = "maria", .health = 40});

  EXPECT_EQ(world.players().at(7).health, 120);
  EXPECT_EQ(world.players().at(8).health, 40);
}

TEST(World, WalksAtTheWalkSpeed) {
  nanommo::World world;
  const uint32_t id = 1;
  world.Join(id, {});
  const nanommo::Coordinate start = world.players().at(id).x;

  world.SetInput(id, 1.0f, 0.0f, false);
  RunOneSecond(world);

  EXPECT_EQ(world.players().at(id).x, start + nanommo::World::kWalkSpeed);
  EXPECT_EQ(world.players().at(id).motion, nanommo::Motion::kWalk);
}

TEST(World, WalksBackwardsFacingAgainstTheWay) {
  for (const bool run : {false, true}) {
    for (const auto& [x, z, yaw] :
         {std::tuple{0.0f, 1.0f, std::numbers::pi_v<float>},
          std::tuple{0.6f, 0.8f, std::atan2(-0.6f, -0.8f)},
          std::tuple{-0.6f, 0.8f, std::atan2(0.6f, -0.8f)}}) {
      nanommo::World world;
      const uint32_t id = 1;
      world.Join(id, {});
      const nanommo::Player start = world.players().at(id);
      world.SetInput(id, x, z, run, false, 0.0f, 0, false, 0, 0.0f, true);
      RunOneSecond(world);

      const nanommo::Player& player = world.players().at(id);
      EXPECT_NEAR(std::hypot(player.x - start.x, player.z - start.z),
                  nanommo::kBackSpeed, 0.01f);
      EXPECT_EQ(player.motion, nanommo::Motion::kBack);
      EXPECT_NEAR(
          std::remainder(player.yaw - yaw, 2.0f * std::numbers::pi_v<float>),
          0.0f, 0.01f);

      world.SetInput(id, 0.0f, 0.0f, run, false, 0.0f, 0, false, 0, 0.0f, true);
      world.Step(kTick);
      EXPECT_EQ(player.motion, nanommo::Motion::kIdle);
      EXPECT_NEAR(
          std::remainder(player.yaw - yaw, 2.0f * std::numbers::pi_v<float>),
          0.0f, 0.01f);
    }
  }
}

TEST(World, DiagonalsAreNoFaster) {
  nanommo::World world;
  const uint32_t id = 1;
  world.Join(id, {});
  const nanommo::Player start = world.players().at(id);

  world.SetInput(id, 1.0f, 1.0f, false);
  RunOneSecond(world);

  const nanommo::Player& end = world.players().at(id);
  EXPECT_NEAR(std::hypot(end.x - start.x, end.z - start.z),
              nanommo::World::kWalkSpeed, 0.015f);
}

TEST(World, FacesTheWayItMoves) {
  nanommo::World world;
  const uint32_t id = 1;
  world.Join(id, {});

  world.SetInput(id, 1.0f, 0.0f, false);
  world.Step(kTick);
  EXPECT_FLOAT_EQ(world.players().at(id).yaw, std::numbers::pi_v<float> / 2);

  world.SetInput(id, 0.0f, -1.0f, false);
  world.Step(kTick);
  EXPECT_FLOAT_EQ(world.players().at(id).yaw, std::numbers::pi_v<float>);
}

TEST(World, KeepsPlayersOnTheGround) {
  nanommo::World world;
  const uint32_t id = 1;
  world.Join(id, {});

  world.SetInput(id, 0.0f, -1.0f, true);
  for (int second = 0; second < 10; ++second) {
    RunOneSecond(world);
  }

  EXPECT_EQ(world.players().at(id).z, -nanommo::Terrain().edge());
  EXPECT_EQ(world.players().at(id).motion, nanommo::Motion::kIdle);
}

TEST(World, WalksTheIslandButNotIntoTheSea) {
  nanommo::IslandShape shape =
      nanommo::PlainShape(*nanommo::ReadWorld(NANOMMO_CONTENT));
  shape.liquid.floats = 0.0f;
  const nanommo::Terrain island(1, shape);
  nanommo::World world(7, island);
  world.Join(1, {.x = 1000.0f});
  EXPECT_EQ(world.players().at(1).x, 0.0f);

  world.SetInput(1, 1.0f, 0.0f, true);
  for (int second = 0; second < 120; ++second) {
    RunOneSecond(world);
    const nanommo::Player& player = world.players().at(1);
    ASSERT_TRUE(island.Walkable(player.x.metres(), player.z.metres()));
  }
  EXPECT_GT(world.players().at(1).x, 50.0f);
  EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kIdle);
}

TEST(World, IgnoresInputThatIsNotANumber) {
  nanommo::World world;
  const uint32_t id = 1;
  world.Join(id, {});
  const nanommo::Coordinate start = world.players().at(id).x;

  world.SetInput(id, std::numeric_limits<float>::quiet_NaN(), 0.0f, false);
  RunOneSecond(world);

  EXPECT_EQ(world.players().at(id).x, start);
}

TEST(World, SpawnsMonstersWithIdsOfTheirOwn) {
  nanommo::World world;

  const uint32_t first = world.Spawn(
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 2.0f, -1.0f));
  const uint32_t second = world.Spawn(
      nanommo::MonsterOf(nanommo::testing::Skeleton(), -3.0f, 0.0f));

  EXPECT_EQ(first, 1u);
  EXPECT_EQ(second, 2u);
  EXPECT_EQ(world.monsters().at(first).home_x, 2.0f);
}

TEST(World, MonstersAfterAPlayerRingThem) {
  nanommo::World world;
  world.Join(1, {.health = 100000});
  for (int i = 0; i < 4; ++i) {
    world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 2.0f, 0.0f));
  }

  RunOneSecond(world);
  RunOneSecond(world);

  std::vector<const nanommo::Monster*> ring;
  for (const auto& [id, monster] : world.monsters()) {
    ring.push_back(&monster);
  }
  for (std::size_t i = 0; i < ring.size(); ++i) {
    for (std::size_t j = i + 1; j < ring.size(); ++j) {
      EXPECT_GE(std::hypot(ring[i]->x.metres() - ring[j]->x.metres(),
                           ring[i]->z.metres() - ring[j]->z.metres()),
                ring[i]->reach * 0.4f);
    }
  }
}

TEST(World, SwingsAtTheMonsterTheyPicked) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword()));
  world.Join(1, {});
  const uint32_t near =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f));
  const uint32_t far = world.Spawn(
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, -1.5f));

  world.Pick(1, far);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  world.Step(kTick);

  const nanommo::Player& player = world.players().at(1);
  EXPECT_EQ(player.motion, nanommo::Motion::kSkill);
  EXPECT_EQ(player.skill, nanommo::testing::kStrike);
  EXPECT_FLOAT_EQ(player.yaw, std::numbers::pi_v<float>);
  RunOneSecond(world);
  EXPECT_EQ(world.monsters().at(near).health, 50);
  EXPECT_EQ(world.monsters().at(far).health, 50 - 15);
}

TEST(World, StartsEachSwingAsACastOfItsOwn) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword()));
  world.Join(1, {});

  world.Pick(1, world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(),
                                               1.0f, 0.0f)));
  world.SetInput(1, 0.0f, 0.0f, false, true);
  world.Step(kTick);
  EXPECT_EQ(world.players().at(1).casts, 1u);
  RunOneSecond(world);
  RunOneSecond(world);
  world.Step(kTick);
  EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kSkill);
  EXPECT_EQ(world.players().at(1).casts, 2u);
}

TEST(World, DoesntSwingWithNothingPicked) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword()));
  world.Join(1, {});
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f));

  world.WalkTo(1, {-4.0f, 0.0f});
  world.SetInput(1, 0.0f, 0.0f, false, true);
  world.Step(kTick);
  EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kRun);
  EXPECT_EQ(world.players().at(1).casts, 0u);
  RunOneSecond(world);
  EXPECT_EQ(world.monsters().at(skeleton).health, 50);
  EXPECT_LT(world.players().at(1).x, -1.0f);

  world.Pick(1, skeleton);
  for (int second = 0; second < 3; ++second) {
    RunOneSecond(world);
  }
  EXPECT_GE(world.players().at(1).casts, 1u);
  EXPECT_LT(world.monsters().at(skeleton).health, 50);
}

TEST(World, KillsMonstersForTheirExperienceAndTheyComeBack) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword()));
  world.Join(1, {.experience = 60});
  nanommo::Monster weak =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f);
  weak.max_health = 10;
  const uint32_t id = world.Spawn(weak);

  world.Pick(1, id);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  RunOneSecond(world);

  EXPECT_EQ(world.monsters().at(id).motion, nanommo::Motion::kDead);
  EXPECT_EQ(world.players().at(1).experience, 110u);
  EXPECT_EQ(world.players().at(1).health, 120);

  world.SetInput(1, 0.0f, 0.0f, false);
  for (int second = 0; second < nanommo::World::kRespawnTime.count();
       ++second) {
    RunOneSecond(world);
  }
  EXPECT_NE(world.monsters().at(id).motion, nanommo::Motion::kDead);
  EXPECT_EQ(world.monsters().at(id).health, 10);
}

TEST(World, UsesTheSkillsTheyKnowOnceTheyreReady) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword(),
                                              nanommo::testing::Kick()));
  world.Join(1, {.z = 1.0f});
  world.Join(2, {.experience = 100, .skills = {1}});
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f));

  world.Pick(1, skeleton);
  world.Pick(2, skeleton);
  world.UseSkill(1, 1);
  world.UseSkill(2, 1);
  world.Step(kTick);
  EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kIdle);
  EXPECT_EQ(world.players().at(2).motion, nanommo::Motion::kSkill);
  for (int tick = 0; tick < 10; ++tick) {
    world.Step(kTick);
  }
  EXPECT_EQ(world.monsters().at(skeleton).health, 50 - 10 - 5);
  EXPECT_LT(world.monsters().at(skeleton).x, 2.5f);
  for (int tick = 0; tick < 3; ++tick) {
    world.Step(kTick);
  }
  const nanommo::Monster& kicked = world.monsters().at(skeleton);
  EXPECT_EQ(kicked.x, 2.5f);

  RunOneSecond(world);
  EXPECT_EQ(world.monsters().at(skeleton).prey, 2u);

  world.UseSkill(2, 1);
  world.Step(kTick);
  EXPECT_NE(world.players().at(2).motion, nanommo::Motion::kSkill);
  for (int second = 0; second < 5; ++second) {
    RunOneSecond(world);
  }
  world.UseSkill(2, 1);
  world.Step(kTick);
  EXPECT_EQ(world.players().at(2).motion, nanommo::Motion::kSkill);
}

TEST(World, SkillsThatLandMoreThanOnceShareTheirDamageAndPushEachTime) {
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Sword(),
                             *nanommo::ParseSkills(R"pb(
                               skills {
                                 id: 1
                                 name: "Whirlwind"
                                 level: 1
                                 effect {
                                   cast_ms: 1000
                                   reach: 5
                                   damage: 25
                                   all: true
                                   blows { at_ms: 300 push: 0.5 }
                                   blows { at_ms: 700 push: 0.5 }
                                 }
                               }
                             )pb")));
  world.Join(1, {.skills = {1}});
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 2.0f));

  world.UseSkill(1, 1);
  world.Step(kTick);
  for (int tick = 0; tick < 5; ++tick) {
    world.Step(kTick);
  }
  nanommo::Coordinate before = world.monsters().at(skeleton).z;
  world.Step(kTick);
  EXPECT_EQ(world.monsters().at(skeleton).health, 50 - 12);
  for (int tick = 0; tick < 3; ++tick) {
    world.Step(kTick);
  }
  EXPECT_EQ(world.monsters().at(skeleton).z, before + 0.5f);

  for (int tick = 0; tick < 4; ++tick) {
    world.Step(kTick);
  }
  before = world.monsters().at(skeleton).z;
  world.Step(kTick);
  EXPECT_EQ(world.monsters().at(skeleton).health, 50 - 12 - 13);
  for (int tick = 0; tick < 3; ++tick) {
    world.Step(kTick);
  }
  EXPECT_EQ(world.monsters().at(skeleton).z, before + 0.5f);
}

constexpr std::string_view kShove = R"pb(
  skills {
    id: 1
    name: "Shove"
    level: 1
    cooldown_ms: 10000
    effect {
      cast_ms: 400
      reach: 5
      damage: 1
      all: true
      blows { at_ms: 100 push: 1 }
    }
  }
)pb";

TEST(World, ACrowdPushesAMonsterNoFurtherThanItsMost) {
  for (const int apart : {0, 1, 3}) {
    nanommo::World world(1, nanommo::Terrain(),
                         nanommo::testing::With(nanommo::testing::Sword(),
                                                *nanommo::ParseSkills(kShove)));
    constexpr int kPlayers = 15;
    for (uint32_t id = 1; id <= kPlayers; ++id) {
      world.Join(id, {.skills = {1}});
    }
    const uint32_t skeleton = world.Spawn(
        nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f));

    float furthest = 0.0f;
    for (int tick = 0; tick < 45; ++tick) {
      for (int i = 0; i < kPlayers; ++i) {
        if (tick == i * apart) {
          world.UseSkill(static_cast<uint32_t>(i) + 1, 1);
        }
      }
      world.Step(kTick);
      furthest = std::max(furthest, world.monsters().at(skeleton).x.metres());
    }
    EXPECT_EQ(world.monsters().at(skeleton).health, 50 - kPlayers);
    EXPECT_GE(furthest, 2.0f - 1e-3f) << apart;
    EXPECT_LE(furthest, 1.0f + nanommo::kMostPushed + 1e-3f) << apart;
  }
}

namespace {

// The monsters beside the player that a Shove moved, of two.
int Shoved(uint32_t seed, nanommo::SkillTable skills) {
  nanommo::World world(
      seed, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Sword(), std::move(skills)));
  world.Join(1, {.skills = {1}});
  for (const float x : {1.0f, -1.0f}) {
    world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), x, 0.0f));
  }
  world.UseSkill(1, 1);
  for (int tick = 0; tick < 3; ++tick) {
    world.Step(kTick);
  }
  int moved = 0;
  for (const auto& [id, monster] : world.monsters()) {
    EXPECT_EQ(monster.health, 49);
    moved += monster.push_x != 0.0f ? 1 : 0;
  }
  return moved;
}

}  // namespace

TEST(World, AKnockbackIsAMatterOfChance) {
  nanommo::SkillTable skills = *nanommo::ParseSkills(kShove);
  nanommo::skills::Effect& effect = *skills.by_id.at(1).mutable_effect();
  EXPECT_EQ(Shoved(1, skills), 2);
  skills.push_chance = 0.0f;
  EXPECT_EQ(Shoved(1, skills), 0);
  effect.set_push_chance(1.0f);
  EXPECT_EQ(Shoved(1, skills), 2);
  effect.set_push_chance(0.0f);
  skills.push_chance = 1.0f;
  EXPECT_EQ(Shoved(1, skills), 0);
  effect.mutable_blows(0)->set_push(0.45f);
  EXPECT_EQ(Shoved(1, skills), 2);
}

TEST(World, AnAreaSkillRollsTheKnockbackOfEachMonster) {
  nanommo::SkillTable skills = *nanommo::ParseSkills(kShove);
  skills.push_chance = 0.5f;
  std::set<int> moved;
  for (uint32_t seed = 1; seed <= 64; ++seed) {
    moved.insert(Shoved(seed, skills));
  }
  EXPECT_EQ(moved, (std::set{0, 1, 2}));
}

TEST(World, AThrowTakesNoLuck) {
  nanommo::SkillTable skills = *nanommo::ParseSkills(kShove);
  skills.push_chance = 0.0f;
  skills.by_id.at(1).mutable_effect()->mutable_blows(0)->set_lift(1.0f);
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Sword(), std::move(skills)));
  world.Join(1, {.skills = {1}});
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f));
  world.UseSkill(1, 1);
  for (int tick = 0; tick < 5; ++tick) {
    world.Step(kTick);
  }
  EXPECT_GT(world.monsters().at(skeleton).height, 0.0f);
}

TEST(World, AMonsterThatWasPushedFarActsThroughPushesForTwoSeconds) {
  nanommo::SkillTable skills = *nanommo::ParseSkills(kShove);
  skills.by_id.at(1).mutable_effect()->mutable_blows(0)->set_push(3.0f);
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Sword(), std::move(skills)));
  for (const auto& [id, z] : {std::pair{1u, 0.0f}, {2u, 1.0f}, {3u, -1.0f}}) {
    world.Join(id, {.z = z, .skills = {1}});
  }
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f));
  const nanommo::Monster& monster = world.monsters().at(skeleton);
  const auto step = [&](int ticks) {
    for (int tick = 0; tick < ticks; ++tick) {
      world.Step(kTick);
    }
  };
  const auto moved = [&](uint32_t id) {
    const int health = monster.health;
    world.UseSkill(id, 1);
    for (int tick = 0; tick < 10 && monster.health == health; ++tick) {
      world.Step(kTick);
    }
    EXPECT_LT(monster.health, health);
    const float before = monster.x.metres();
    step(2);
    return monster.x.metres() - before;
  };

  EXPECT_GT(moved(1), 0.5f);
  step(1);
  EXPECT_NEAR(monster.x.metres(), 1.0f + nanommo::kMostPushed, 1e-3f);
  EXPECT_LE(moved(2), 0.0f);
  EXPECT_EQ(monster.motion, nanommo::Motion::kAttack);
  step(45);
  EXPECT_GT(moved(3), 0.5f);
}

TEST(World, BlowsThatLiftThrowAMonsterUpAndBlowsInTheAirKeepItThere) {
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Sword(),
                             *nanommo::ParseSkills(R"pb(
                               skills {
                                 id: 1
                                 name: "Launch"
                                 level: 1
                                 effect {
                                   cast_ms: 1000
                                   reach: 5
                                   damage: 4
                                   blows { at_ms: 100 lift: 1.5 }
                                   blows { at_ms: 600 }
                                 }
                               }
                             )pb")));
  world.Join(1, {.skills = {1}});
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 1.0f));
  world.Pick(1, skeleton);

  world.UseSkill(1, 1);
  for (int tick = 0; tick < 3; ++tick) {
    world.Step(kTick);
  }
  EXPECT_GT(world.monsters().at(skeleton).rise, 0.0f);
  float top = 0.0f;
  for (int tick = 0; tick < 9; ++tick) {
    world.Step(kTick);
    top = std::max(top, world.monsters().at(skeleton).height);
  }
  EXPECT_NEAR(top, 1.5f, 0.1f);

  EXPECT_LT(world.monsters().at(skeleton).rise, 0.0f);
  const float caught = world.monsters().at(skeleton).height;
  world.Step(kTick);
  world.Step(kTick);
  EXPECT_GT(world.monsters().at(skeleton).height, 0.0f);
  EXPECT_GT(world.monsters().at(skeleton).rise, 0.0f);
  EXPECT_GT(caught, 0.0f);

  RunOneSecond(world);
  EXPECT_EQ(world.monsters().at(skeleton).height, 0.0f);
  EXPECT_EQ(world.monsters().at(skeleton).rise, 0.0f);
}

constexpr std::string_view kSkip = R"pb(
  skills {
    id: 1
    name: "Skip"
    level: 1
    replaces: 9
    effect {
      cast_ms: 1000
      reach: 6
      damage: 30
      hops: true
      blows { at_ms: 100 }
      blows { at_ms: 200 }
      blows { at_ms: 300 }
    }
    look {
      spots { at_ms: 50 }
      spots { at_ms: 150 }
      spots { at_ms: 250 }
      spots { at_ms: 900 home: true }
    }
  }
)pb";

TEST(World, ASkillKeepsItsTargetAndTheNextOneTakesTheLastPick) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword(),
                                              *nanommo::ParseSkills(R"pb(
                                                skills {
                                                  id: 1
                                                  name: "Flurry"
                                                  level: 1
                                                  effect {
                                                    cast_ms: 500
                                                    reach: 5
                                                    damage: 20
                                                    blows { at_ms: 100 }
                                                    blows { at_ms: 400 }
                                                  }
                                                }
                                              )pb")));
  world.Join(1, {.skills = {1}});
  const uint32_t first =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 2.0f));
  const uint32_t second =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 2.0f));
  world.Pick(1, first);
  world.UseSkill(1, 1);
  for (int tick = 0; tick < 4; ++tick) {
    world.Step(kTick);
  }

  world.Pick(1, second);
  EXPECT_EQ(world.players().at(1).target, first);
  world.UseSkill(1, 1);
  for (int tick = 0; tick < 6; ++tick) {
    world.Step(kTick);
  }
  EXPECT_EQ(world.monsters().at(first).health, 50 - 20);
  EXPECT_EQ(world.monsters().at(second).health, 50);

  RunOneSecond(world);
  EXPECT_EQ(world.monsters().at(first).health, 50 - 20);
  EXPECT_EQ(world.monsters().at(second).health, 50 - 20);
}

TEST(World, HopsShareTheBlowsAmongTheMonstersInReach) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword(),
                                              *nanommo::ParseSkills(kSkip)));
  world.Join(1, {.skills = {1}});
  const auto spawn = [&](float x, float z) {
    return world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), x, z));
  };
  const uint32_t beside = spawn(2.0f, 2.0f);
  const uint32_t target = spawn(0.0f, 2.0f);
  const uint32_t far = spawn(0.0f, 20.0f);
  world.Pick(1, target);

  world.UseSkill(1, 1);
  RunOneSecond(world);

  EXPECT_EQ(world.monsters().at(target).health, 50 - 20);
  EXPECT_EQ(world.monsters().at(beside).health, 50 - 10);
  EXPECT_EQ(world.monsters().at(far).health, 50);
}

TEST(World, OneWhoKnewARemovedSkillKnowsTheOneThatReplacesIt) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword(),
                                              *nanommo::ParseSkills(kSkip)));
  world.Join(1, {.skills = {9}});

  EXPECT_TRUE(world.players().at(1).skills.contains(1));
  EXPECT_FALSE(world.players().at(1).skills.contains(9));
}

TEST(World, OneWhoKnewCycloneOrWhirlwindKnowsSeveringMoon) {
  constexpr uint32_t kWhirlwind = 4;
  constexpr uint32_t kCyclone = 13;
  constexpr uint32_t kSeveringMoon = 14;
  const absl::StatusOr<nanommo::Content> game =
      nanommo::ReadContent(NANOMMO_CONTENT);
  ASSERT_TRUE(game.ok()) << game.status();
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Sword(), game->skills));
  world.Join(1, {.skills = {kCyclone}});
  world.Join(2, {.skills = {kWhirlwind, kCyclone, kSeveringMoon}});

  for (const uint32_t id : {1u, 2u}) {
    const auto& skills = world.players().at(id).skills;
    EXPECT_TRUE(skills.contains(kSeveringMoon));
    EXPECT_FALSE(skills.contains(kCyclone));
    EXPECT_FALSE(skills.contains(kWhirlwind));
  }
}

constexpr std::string_view kBlast = R"pb(
  skills {
    id: 1
    name: "Blast"
    level: 1
    effect {
      cast_ms: 1000
      reach: 10
      damage: 20
      blast: 3
      blows { at_ms: 100 }
      blows { at_ms: 500 push: 1 }
    }
  }
)pb";

TEST(World, ABlastHitsWhatStandsAroundTheTargetAndPushesItOutward) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword(),
                                              *nanommo::ParseSkills(kBlast)));
  world.Join(1, {.skills = {1}});
  const auto spawn = [&](float x, float z) {
    return world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), x, z));
  };
  const uint32_t target = spawn(0.0f, 8.0f);
  const uint32_t beside = spawn(2.0f, 8.0f);
  const uint32_t nearer = spawn(0.0f, 2.0f);
  world.Pick(1, target);

  world.UseSkill(1, 1);
  for (int tick = 0; tick < 4; ++tick) {
    world.Step(kTick);
  }
  EXPECT_EQ(world.monsters().at(target).health, 50 - 10);
  EXPECT_EQ(world.monsters().at(beside).health, 50 - 10);
  EXPECT_EQ(world.monsters().at(nearer).health, 50);
  while (world.monsters().at(beside).health == 50 - 10) {
    world.Step(kTick);
  }

  EXPECT_FLOAT_EQ(world.monsters().at(beside).push_x, 1.0f);
  EXPECT_FLOAT_EQ(world.monsters().at(beside).push_z, 0.0f);
  EXPECT_FLOAT_EQ(world.monsters().at(target).push_x, 0.0f);
  EXPECT_FLOAT_EQ(world.monsters().at(target).push_z, 1.0f);
}

TEST(World, ABlastStaysWhereItsFirstBlowWas) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword(),
                                              *nanommo::ParseSkills(kBlast)));
  world.Join(1, {.skills = {1}});
  nanommo::Monster weak =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 8.0f);
  weak.health = weak.max_health = 5;
  const uint32_t target = world.Spawn(weak);
  const uint32_t beside =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 2.0f, 8.0f));
  world.Pick(1, target);

  world.UseSkill(1, 1);
  for (int tick = 0; tick < 4; ++tick) {
    world.Step(kTick);
  }
  ASSERT_EQ(world.monsters().at(target).motion, nanommo::Motion::kDead);
  for (int tick = 0; tick < 10; ++tick) {
    world.Step(kTick);
  }

  EXPECT_EQ(world.monsters().at(beside).health, 50 - 20);
}

TEST(World, PlayersTakingTurnsCantKeepAMonsterInTheAirForGood) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword(),
                                              *nanommo::ParseSkills(R"pb(
                                                skills {
                                                  id: 1
                                                  name: "Launch"
                                                  level: 1
                                                  effect {
                                                    cast_ms: 400
                                                    reach: 5
                                                    damage: 1
                                                    blows { at_ms: 100 lift: 1 }
                                                  }
                                                }
                                              )pb")));
  world.Join(1, {.skills = {1}});
  world.Join(2, {.x = 0.5f, .skills = {1}});
  nanommo::Monster tough =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 1.0f);
  tough.health = tough.max_health = 1000;
  const uint32_t skeleton = world.Spawn(tough);
  world.Pick(1, skeleton);
  world.Pick(2, skeleton);

  float longest = 0.0f;
  float up_for = 0.0f;
  for (int tick = 0; tick < 60; ++tick) {
    world.UseSkill(tick % 2 == 0 ? 1 : 2, 1);
    world.Step(kTick);
    const bool up = world.monsters().at(skeleton).height > 0.0f;
    up_for = up ? up_for + 0.05f : 0.0f;
    longest = std::max(longest, up_for);
  }
  EXPECT_GT(longest, 1.5f);
  EXPECT_LT(longest, 2.6f);

  nanommo::World fresh(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword(),
                                              *nanommo::ParseSkills(R"pb(
                                                skills {
                                                  id: 1
                                                  name: "Launch"
                                                  level: 1
                                                  effect {
                                                    cast_ms: 400
                                                    reach: 5
                                                    damage: 1
                                                    blows { at_ms: 100 lift: 1 }
                                                  }
                                                }
                                              )pb")));
  fresh.Join(1, {.skills = {1}});
  const uint32_t other = fresh.Spawn(tough);
  fresh.Pick(1, other);
  fresh.UseSkill(1, 1);
  RunOneSecond(fresh);
  ASSERT_EQ(fresh.monsters().at(other).height, 0.0f);
  fresh.UseSkill(1, 1);
  for (int tick = 0; tick < 4; ++tick) {
    fresh.Step(kTick);
  }
  EXPECT_EQ(fresh.monsters().at(other).height, 0.0f);
  EXPECT_LE(fresh.monsters().at(other).rise, 0.0f);

  for (int second = 0; second < 2; ++second) {
    RunOneSecond(fresh);
  }
  fresh.UseSkill(1, 1);
  for (int tick = 0; tick < 4; ++tick) {
    fresh.Step(kTick);
  }
  EXPECT_GT(fresh.monsters().at(other).height, 0.0f);
}

TEST(World, HoldingSpaceGoesThroughTheChainOfSwingsAndBackToTheFirst) {
  const absl::StatusOr<nanommo::SkillTable> skills = nanommo::ParseSkills(R"pb(
    attack: 1
    skills {
      id: 1
      name: "Strike"
      level: 1
      effect { weapon: true pace: 0.5 }
      next: 2
      window_ms: 500
    }
    skills {
      id: 2
      name: "Return Cut"
      level: 1
      effect { weapon: true pace: 0.5 }
      next: 3
      window_ms: 500
    }
    skills {
      id: 3
      name: "Overhead Cut"
      level: 1
      effect { weapon: true }
    }
  )pb");
  ASSERT_TRUE(skills.ok());
  EXPECT_EQ(skills->starting, (std::set<uint32_t>{1, 2, 3}));
  nanommo::World world(
      1, nanommo::Terrain(),
      std::make_shared<const nanommo::Content>(nanommo::Content{
          .items = nanommo::testing::Sword(), .skills = *skills}));
  world.Join(1, {});
  nanommo::Monster sturdy =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f);
  sturdy.max_health = 1000;
  world.Pick(1, world.Spawn(sturdy));

  std::vector<uint32_t> swings;
  uint32_t casts = 0;
  world.SetInput(1, 0.0f, 0.0f, false, true);
  for (int tick = 0; tick < 90; ++tick) {
    world.Step(kTick);
    const nanommo::Player& player = world.players().at(1);
    if (player.casts != casts) {
      casts = player.casts;
      swings.push_back(player.skill);
    }
  }
  EXPECT_EQ(swings, (std::vector<uint32_t>{1, 2, 3, 1}));

  world.SetInput(1, 0.0f, 0.0f, false, false);
  for (int second = 0; second < 2; ++second) {
    RunOneSecond(world);
  }
  world.SetInput(1, 0.0f, 0.0f, false, true);
  world.Step(kTick);
  EXPECT_EQ(world.players().at(1).skill, 1u);
  EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kSkill);
}

TEST(World, AQuickSwingTakesItsShareOfWhatTheLevelAddsToo) {
  const absl::StatusOr<nanommo::SkillTable> skills = nanommo::ParseSkills(R"pb(
    attack: 1
    skills {
      id: 1
      name: "Strike"
      level: 1
      effect { weapon: true pace: 0.5 }
    }
  )pb");
  ASSERT_TRUE(skills.ok());
  nanommo::World world(
      1, nanommo::Terrain(),
      std::make_shared<const nanommo::Content>(nanommo::Content{
          .items = nanommo::testing::Sword(), .skills = *skills}));
  world.Join(1, {.experience = 300});
  ASSERT_EQ(nanommo::LevelFor(300).number, 3);
  nanommo::Monster tough =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 1.0f);
  tough.health = tough.max_health = 1000;
  const uint32_t skeleton = world.Spawn(tough);
  world.Pick(1, skeleton);

  world.SetInput(1, 0.0f, 0.0f, false, true);
  for (int tick = 0; tick < 12; ++tick) {
    world.Step(kTick);
  }
  EXPECT_EQ(world.monsters().at(skeleton).health, 1000 - 8 - 5);
}

TEST(World, StridesTakeThePlayerAlongTheWayTheyFacedAsTheSkillStarted) {
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Sword(),
                             *nanommo::ParseSkills(R"pb(
                               skills {
                                 id: 1
                                 name: "Dash"
                                 level: 1
                                 effect {
                                   cast_ms: 1000
                                   hit_ms: 500
                                   reach: 6
                                   damage: 4
                                   strides { at_ms: 200 }
                                   strides { at_ms: 400 ahead: 4 ease: SNAP }
                                 }
                               }
                             )pb")));
  world.Join(1, {.skills = {1}});
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 3.0f, 0.0f));
  world.Pick(1, skeleton);
  world.UseSkill(1, 1);

  for (int tick = 0; tick < 4; ++tick) {
    world.Step(kTick);
  }
  EXPECT_EQ(world.players().at(1).x, 0.0f);
  world.Step(kTick);
  world.Step(kTick);
  const float halfway = world.players().at(1).x.metres();
  EXPECT_GT(halfway, 2.0f);
  EXPECT_LT(halfway, 4.0f);
  for (int tick = 0; tick < 4; ++tick) {
    world.Step(kTick);
  }
  EXPECT_EQ(world.players().at(1).x, 4.0f);
  EXPECT_EQ(world.players().at(1).z, 0.0f);

  RunOneSecond(world);
  EXPECT_NE(world.players().at(1).motion, nanommo::Motion::kSkill);
  EXPECT_EQ(world.players().at(1).x, 4.0f);
}

TEST(World, SkillsWithAnArcHitOnlyWhatsInFront) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword(),
                                              *nanommo::ParseSkills(R"pb(
                                                skills {
                                                  id: 1
                                                  name: "Phoenix Arc"
                                                  level: 1
                                                  effect {
                                                    cast_ms: 1000
                                                    hit_ms: 500
                                                    reach: 5
                                                    damage: 20
                                                    all: true
                                                    arc: 90
                                                  }
                                                }
                                              )pb")));
  world.Join(1, {.skills = {1}});
  const uint32_t ahead =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 3.0f));
  const uint32_t behind = world.Spawn(
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, -3.0f));

  world.UseSkill(1, 1);
  RunOneSecond(world);
  EXPECT_EQ(world.monsters().at(ahead).health, 50 - 20);
  EXPECT_EQ(world.monsters().at(behind).health, 50);
}

TEST(World, SkillsThatHitOneMonsterRunUpToTheOnePicked) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword(),
                                              nanommo::testing::Kick()));
  world.Join(1, {.experience = 100, .skills = {1}});
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 6.0f, 0.0f));

  world.UseSkill(1, 1);
  world.Step(kTick);
  EXPECT_NE(world.players().at(1).motion, nanommo::Motion::kSkill);
  EXPECT_FALSE(world.players().at(1).cooldowns.contains(1));

  world.Pick(1, skeleton);
  world.UseSkill(1, 1);
  world.Step(kTick);
  const nanommo::Player& player = world.players().at(1);
  EXPECT_EQ(player.motion, nanommo::Motion::kRun);
  EXPECT_GT(player.x, 0.0f);
  EXPECT_FLOAT_EQ(player.yaw, std::numbers::pi_v<float> / 2);
  EXPECT_FALSE(player.cooldowns.contains(1));
  for (int second = 0; second < 2; ++second) {
    RunOneSecond(world);
  }
  EXPECT_TRUE(world.players().at(1).cooldowns.contains(1));
  EXPECT_LT(world.monsters().at(skeleton).health, 50);
}

TEST(World, WalkingOffCallsOffTheRunUp) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword(),
                                              nanommo::testing::Kick()));
  world.Join(1, {.experience = 100, .skills = {1}});
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 6.0f, 0.0f));

  world.Pick(1, skeleton);
  world.UseSkill(1, 1);
  world.Step(kTick);
  world.SetInput(1, -1.0f, 0.0f, false);
  world.Step(kTick);
  world.SetInput(1, 0.0f, 0.0f, false);
  for (int second = 0; second < 2; ++second) {
    RunOneSecond(world);
  }
  EXPECT_FALSE(world.players().at(1).cooldowns.contains(1));
  EXPECT_EQ(world.monsters().at(skeleton).health, 50);
}

TEST(World, WalksWhereThePlayerAskedByItself) {
  nanommo::World world;
  world.Join(1, {});

  world.WalkTo(1, {4.0f, 3.0f});
  world.Step(kTick);
  EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kRun);
  for (int second = 0; second < 3; ++second) {
    RunOneSecond(world);
  }
  const nanommo::Player& player = world.players().at(1);
  EXPECT_EQ(player.x, 4.0f);
  EXPECT_EQ(player.z, 3.0f);
  EXPECT_EQ(player.motion, nanommo::Motion::kIdle);
  EXPECT_TRUE(player.way.empty());

  world.WalkTo(1, {40.0f, 0.0f});
  EXPECT_TRUE(world.players().at(1).way.empty());
}

TEST(World, PutsAPlayerWhereTheyAskAtOnceIfTheyCanStandThere) {
  nanommo::World world;
  world.Join(1, {});
  world.WalkTo(1, {4.0f, 3.0f});
  ASSERT_FALSE(world.players().at(1).way.empty());

  EXPECT_TRUE(world.Teleport(1, {3.0f, -2.0f}).ok());
  const nanommo::Player& player = world.players().at(1);
  EXPECT_EQ(player.x, 3.0f);
  EXPECT_EQ(player.z, -2.0f);
  EXPECT_TRUE(player.way.empty());

  EXPECT_EQ(world.Teleport(1, {40.0f, 0.0f}).code(),
            absl::StatusCode::kInvalidArgument);
  EXPECT_EQ(player.x, 3.0f);
  EXPECT_EQ(player.z, -2.0f);
}

TEST(World, SetsPlayersDownBesideABeast) {
  nanommo::monsters::Kind beast = nanommo::testing::Skeleton();
  beast.mutable_fight()->set_reach(3.2f);
  beast.mutable_fight()->set_sight(0.0f);
  nanommo::World world;
  const uint32_t id = world.Spawn(nanommo::MonsterOf(beast, 3.0f, 1.0f));
  const nanommo::Monster& monster = world.monsters().at(id);
  const auto apart = [&](uint32_t player) {
    return nanommo::DistanceBetween(nanommo::At(world.players().at(player)),
                                    nanommo::At(monster));
  };

  world.Join(1, {.x = 3.0f, .z = 1.0f});
  EXPECT_GE(apart(1), nanommo::RoomOf(monster));
  EXPECT_LT(apart(1), nanommo::RoomOf(monster) + 1.0f);

  world.Join(2, {.x = -3.0f, .z = -3.0f});
  EXPECT_EQ(world.players().at(2).x, -3.0f);
  ASSERT_TRUE(world.Teleport(2, {.x = 3.5f, .z = 1.0f}).ok());
  EXPECT_GE(apart(2), nanommo::RoomOf(monster));
  EXPECT_LT(apart(2), nanommo::RoomOf(monster) + 1.0f);
}

TEST(World, PutsTheDeadNowhere) {
  nanommo::World world;
  world.Join(1, {.x = 2.0f});
  world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 3.0f, 0.0f));
  for (int second = 0; second < 18; ++second) {
    RunOneSecond(world);
  }
  ASSERT_EQ(world.players().at(1).motion, nanommo::Motion::kDead);

  EXPECT_EQ(world.Teleport(1, {4.0f, 3.0f}).code(),
            absl::StatusCode::kFailedPrecondition);
  EXPECT_EQ(world.players().at(1).x, 2.0f);
}

TEST(World, MonstersLeaveAPlayerTheyCantSeeAlone) {
  nanommo::World world;
  world.Join(1, {.x = 2.0f});
  world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 3.0f, 0.0f));

  world.Vanish(1);
  for (int second = 0; second < 18; ++second) {
    RunOneSecond(world);
  }
  EXPECT_EQ(world.players().at(1).health, 100);
  std::vector<nanommo::Notice> notices = world.TakeNotices();
  ASSERT_EQ(notices.size(), 1u);
  EXPECT_EQ(notices[0].player, 1u);
  EXPECT_EQ(notices[0].text, "Nobody can see you now.");

  world.Vanish(1);
  notices = world.TakeNotices();
  ASSERT_EQ(notices.size(), 1u);
  EXPECT_EQ(notices[0].text, "Everyone can see you again.");
  for (int second = 0; second < 18; ++second) {
    RunOneSecond(world);
  }
  EXPECT_LT(world.players().at(1).health, 100);
}

TEST(World, NothingHurtsAnInvinciblePlayer) {
  nanommo::World world;
  world.Join(1, {.x = 2.0f, .invincible = true});
  world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 3.0f, 0.0f));

  for (int second = 0; second < 18; ++second) {
    RunOneSecond(world);
  }
  EXPECT_EQ(world.players().at(1).health, 100);

  world.Shield(1);
  const std::vector<nanommo::Notice> notices = world.TakeNotices();
  ASSERT_EQ(notices.size(), 1u);
  EXPECT_EQ(notices[0].text, "You can be hurt again.");
  for (int second = 0; second < 18; ++second) {
    RunOneSecond(world);
  }
  EXPECT_LT(world.players().at(1).health, 100);
}

TEST(World, TheKeysCallOffAWalk) {
  nanommo::World world;
  world.Join(1, {});
  world.WalkTo(1, {5.0f, 0.0f});
  world.Step(kTick);
  world.SetInput(1, 0.0f, 1.0f, false);
  world.Step(kTick);
  world.SetInput(1, 0.0f, 0.0f, false);
  RunOneSecond(world);
  EXPECT_TRUE(world.players().at(1).way.empty());
  EXPECT_LT(world.players().at(1).x, 1.0f);
}

TEST(World, SwingingRunsUpToThePickedMonster) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword()));
  world.Join(1, {});
  const uint32_t skeleton = world.Spawn(
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, -5.0f));

  world.Pick(1, skeleton);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  world.Step(kTick);
  EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kRun);
  EXPECT_LT(world.players().at(1).z, 0.0f);
  for (int second = 0; second < 3; ++second) {
    RunOneSecond(world);
  }
  EXPECT_LT(world.monsters().at(skeleton).health, 50);
}

TEST(World, SwingingStopsAtTheEdgeOfALargeMonster) {
  const auto swings_from = [](float girth) {
    nanommo::World world(1, nanommo::Terrain(),
                         nanommo::testing::With(nanommo::testing::Sword()));
    world.Join(1, {});
    nanommo::Monster large =
        nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, -5.0f);
    large.girth = girth;
    large.sight = 0.0f;
    large.wander = 0.0f;
    const uint32_t id = world.Spawn(large);
    world.Pick(1, id);
    world.SetInput(1, 0.0f, 0.0f, false, true);
    for (int tick = 0; tick < 80; ++tick) {
      world.Step(kTick);
      if (world.players().at(1).motion == nanommo::Motion::kSkill) {
        break;
      }
    }
    EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kSkill);
    for (int tick = 0; tick < 30; ++tick) {
      world.Step(kTick);
    }
    EXPECT_LT(world.monsters().at(id).health, 50);
    return world.players().at(1).z.metres() + 5.0f;
  };

  EXPECT_NEAR(swings_from(2.5f), swings_from(0.0f) + 2.5f, 0.3f);
}

TEST(World, StridesThatCloseStopShortOfTheTargetsEdge) {
  const auto stops_at = [](float girth) {
    nanommo::World world(
        1, nanommo::Terrain(),
        nanommo::testing::With(nanommo::testing::Sword(),
                               *nanommo::ParseSkills(R"pb(
                                 skills {
                                   id: 1
                                   name: "Dash"
                                   level: 1
                                   effect {
                                     cast_ms: 1000
                                     hit_ms: 500
                                     reach: 9
                                     damage: 4
                                     closes: true
                                     strides { at_ms: 200 }
                                     strides { at_ms: 400 ahead: 9 }
                                   }
                                 }
                               )pb")));
    world.Join(1, {.skills = {1}});
    nanommo::Monster large =
        nanommo::MonsterOf(nanommo::testing::Skeleton(), 6.0f, 0.0f);
    large.girth = girth;
    large.sight = 0.0f;
    large.wander = 0.0f;
    world.Pick(1, world.Spawn(large));
    world.UseSkill(1, 1);
    for (int tick = 0; tick < 9; ++tick) {
      world.Step(kTick);
    }
    return world.players().at(1).x.metres();
  };

  EXPECT_NEAR(stops_at(0.0f), 4.8f, 0.05f);
  EXPECT_NEAR(stops_at(2.0f), 2.8f, 0.05f);
}

TEST(World, SkillsLandOnALargeMonsterWhoseEdgeIsInReach) {
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(
          nanommo::testing::Sword(), *nanommo::ParseSkills(R"pb(
            skills {
              id: 1
              name: "Frost Nova"
              level: 1
              effect { cast_ms: 1000 hit_ms: 500 reach: 3 damage: 20 all: true }
            }
          )pb")));
  world.Join(1, {.skills = {1}});
  const auto spawn = [&](float x, float girth) {
    nanommo::Monster monster =
        nanommo::MonsterOf(nanommo::testing::Skeleton(), x, 0.0f);
    monster.girth = girth;
    monster.sight = 0.0f;
    monster.wander = 0.0f;
    return world.Spawn(monster);
  };
  const uint32_t large = spawn(5.0f, 2.2f);
  const uint32_t slim = spawn(-5.0f, 0.0f);

  world.UseSkill(1, 1);
  RunOneSecond(world);

  EXPECT_EQ(world.monsters().at(large).health, 50 - 20);
  EXPECT_EQ(world.monsters().at(slim).health, 50);
}

TEST(World, SwingingRunsRoundATreeToThePickedMonster) {
  const nanommo::Terrain island(
      1, nanommo::PlainShape(*nanommo::ReadWorld(NANOMMO_CONTENT)));
  nanommo::Paths paths(island);
  const auto tree =
      std::ranges::find_if(island.trees(), [&paths](const nanommo::Tree& t) {
        return paths.Open({t.x - 2, t.z}) && paths.Open({t.x + 2, t.z}) &&
               paths.Open({t.x, t.z - 2}) && paths.Open({t.x, t.z + 2});
      });
  ASSERT_NE(tree, island.trees().end());
  nanommo::World world(1, island,
                       nanommo::testing::With(nanommo::testing::Sword()));
  world.Join(1, {.x = tree->x - 2, .z = tree->z});
  const uint32_t skeleton = world.Spawn(
      nanommo::MonsterOf(nanommo::testing::Skeleton(), tree->x + 2, tree->z));

  world.Pick(1, skeleton);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  world.Step(kTick);
  EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kRun);
  EXPECT_FALSE(world.players().at(1).chase.empty());
  for (int second = 0; second < 4; ++second) {
    RunOneSecond(world);
  }
  EXPECT_LT(world.monsters().at(skeleton).health, 50);
}

TEST(World, LearnsSkillsFromATrainerFromTheirLevel) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword(),
                                              nanommo::testing::Kick()));
  const uint32_t trainer =
      world.Spawn(nanommo::Npc{.name = "Trainer", .x = 3.0f, .teaches = {1}});
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f));
  world.Join(1, {.experience = 100});
  world.Pick(1, skeleton);
  world.Join(2, {});
  world.Join(3, {.x = -2.0f, .experience = 100});

  EXPECT_TRUE(world.townsfolk().Learn(1, trainer, 1).ok());
  EXPECT_EQ(world.townsfolk().Learn(1, trainer, 1).message(),
            "You know Kick already.");
  world.UseSkill(1, 1);
  world.Step(kTick);
  EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kSkill);

  EXPECT_EQ(world.townsfolk().Learn(2, trainer, 1).message(),
            "You can learn Kick from level 2.");
  EXPECT_FALSE(world.players().at(2).skills.contains(1));
  EXPECT_EQ(world.townsfolk().Learn(3, trainer, 1).message(),
            "You're too far away to learn from the Trainer.");
}

TEST(World, BuysFromAMerchantForGoldAndWearsAPet) {
  const auto content = std::make_shared<nanommo::Content>(
      *nanommo::testing::With(nanommo::testing::Sword()));
  nanommo::items::Item& kitten = content->items.by_id[31];
  kitten.set_id(31);
  kitten.set_name("Kitten");
  kitten.mutable_equip()->set_slot(nanommo::items::SLOT_PET);
  nanommo::World world(1, nanommo::Terrain(), content);
  const uint32_t merchant = world.Spawn(
      nanommo::Npc{.name = "Merchant", .x = 3.0f, .sells = {{31, 150}}});
  world.Join(1, {});
  world.Join(2, {.x = -2.0f});

  ASSERT_TRUE(world.GiveGold(1, 149).ok());
  EXPECT_EQ(world.townsfolk().Buy(1, merchant, 31).message(),
            "That costs 150 aurei, and you have less.");
  EXPECT_EQ(world.players().at(1).inventory.gold(), 149u);
  ASSERT_TRUE(world.GiveGold(1, 1).ok());
  ASSERT_TRUE(world.townsfolk().Buy(1, merchant, 31).ok());
  EXPECT_EQ(world.players().at(1).inventory.gold(), 0u);
  const nanommo::items::Stack* bought =
      world.players().at(1).inventory.At(nanommo::InBag(0));
  ASSERT_NE(bought, nullptr);
  EXPECT_EQ(bought->item(), 31u);

  ASSERT_TRUE(world.bags()
                  .Move(1, nanommo::InBag(0),
                        nanommo::Worn(nanommo::items::SLOT_PET), 0)
                  .ok());
  EXPECT_EQ(nanommo::WornOf(world.players().at(1)),
            (std::vector<uint32_t>{31}));

  EXPECT_EQ(world.townsfolk().Buy(1, merchant, 1).message(),
            "Nobody here sells that.");
  ASSERT_TRUE(world.GiveGold(2, 150).ok());
  EXPECT_EQ(world.townsfolk().Buy(2, merchant, 31).message(),
            "You're too far away to buy from the Merchant.");
  EXPECT_EQ(world.players().at(2).inventory.gold(), 150u);
}

TEST(World, BuysAStackAtMostAndAllOfItOrNone) {
  const auto content = std::make_shared<nanommo::Content>(
      *nanommo::testing::With(nanommo::testing::Sword()));
  nanommo::items::Item& potion = content->items.by_id[2];
  potion.set_id(2);
  potion.set_name("Health Potion");
  potion.set_stack(10);
  nanommo::World world(1, nanommo::Terrain(), content);
  const uint32_t merchant = world.Spawn(
      nanommo::Npc{.name = "Merchant", .x = 3.0f, .sells = {{2, 8}}});
  world.Join(1, {});
  const nanommo::Inventory& bag = world.players().at(1).inventory;
  const auto potions = [&] {
    uint32_t count = 0;
    for (const auto& [slot, stack] : bag.items().bag()) {
      count += stack.item() == 2 ? nanommo::CountOf(stack) : 0;
    }
    return count;
  };

  ASSERT_TRUE(world.GiveGold(1, 120).ok());
  ASSERT_TRUE(world.townsfolk().Buy(1, merchant, 2, 5).ok());
  EXPECT_EQ(bag.gold(), 80u);
  EXPECT_EQ(potions(), 5u);

  ASSERT_TRUE(world.townsfolk().Buy(1, merchant, 2, 4'000'000'000).ok());
  EXPECT_EQ(bag.gold(), 0u);
  EXPECT_EQ(potions(), 15u);

  ASSERT_TRUE(world.GiveGold(1, 39).ok());
  EXPECT_EQ(world.townsfolk().Buy(1, merchant, 2, 5).message(),
            "That costs 40 aurei, and you have less.");
  EXPECT_EQ(bag.gold(), 39u);
  EXPECT_EQ(potions(), 15u);

  ASSERT_TRUE(world.GiveGold(1, 5000).ok());
  while (potions() < 10 * nanommo::kBagSlots - 5) {
    ASSERT_TRUE(world.townsfolk().Buy(1, merchant, 2, 5).ok());
  }
  const uint32_t left = bag.gold();
  EXPECT_EQ(world.townsfolk().Buy(1, merchant, 2, 10).code(),
            absl::StatusCode::kResourceExhausted);
  EXPECT_EQ(bag.gold(), left);
  EXPECT_EQ(potions(), 10 * nanommo::kBagSlots - 5);
}

TEST(World, CarriesAPlayerAtThePaceOfTheMountTheyWear) {
  const auto content = std::make_shared<nanommo::Content>(
      *nanommo::testing::With(nanommo::testing::Sword()));
  nanommo::items::Item& horse = content->items.by_id[37];
  horse.set_id(37);
  horse.set_name("Horse");
  horse.mutable_equip()->set_slot(nanommo::items::SLOT_MOUNT);
  horse.mutable_mount()->set_walk(2.0f);
  horse.mutable_mount()->set_run(6.0f);
  nanommo::World world(1, nanommo::Terrain(), content);
  world.Join(1, {});
  ASSERT_TRUE(world.GiveItem(1, "Horse", 1).ok());
  float way = 1.0f;
  const auto pace = [&](bool run) {
    const float from = world.players().at(1).x.metres();
    world.SetInput(1, way, 0.0f, run);
    for (int tick = 0; tick < 10; ++tick) {
      world.Step(kTick);
    }
    way = -way;
    return 2.0f * std::fabs(world.players().at(1).x.metres() - from);
  };
  const nanommo::protocol::Place saddle =
      nanommo::Worn(nanommo::items::SLOT_MOUNT);

  EXPECT_NEAR(pace(true), nanommo::World::kRunSpeed, 0.01f);
  ASSERT_TRUE(world.bags().Move(1, nanommo::InBag(0), saddle, 0).ok());
  EXPECT_TRUE(nanommo::WornOf(world.players().at(1)).empty());
  EXPECT_NEAR(pace(true), nanommo::World::kRunSpeed, 0.01f);

  ASSERT_TRUE(world.Ride(1).ok());
  EXPECT_EQ(nanommo::WornOf(world.players().at(1)),
            (std::vector<uint32_t>{37}));
  EXPECT_NEAR(pace(true), 6.0f, 0.01f);
  EXPECT_NEAR(pace(false), 2.0f, 0.01f);
  world.SetInput(1, 1.0f, 0.0f, false, false, 0.0f, 0, false, 0, 0.0f, true);
  world.Step(kTick);
  EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kWalk);
  EXPECT_NEAR(world.players().at(1).yaw, 0.5f * std::numbers::pi_v<float>,
              0.001f);
  ASSERT_TRUE(world.Ride(1).ok());
  EXPECT_TRUE(nanommo::WornOf(world.players().at(1)).empty());
  EXPECT_NEAR(pace(true), nanommo::World::kRunSpeed, 0.01f);

  ASSERT_TRUE(world.Ride(1).ok());
  ASSERT_TRUE(world.bags().Move(1, saddle, nanommo::InBag(0), 0).ok());
  EXPECT_NEAR(pace(true), nanommo::World::kRunSpeed, 0.01f);
}

TEST(World, ThrowsARiderOffInAFight) {
  const auto content = std::make_shared<nanommo::Content>(
      *nanommo::testing::With(nanommo::testing::Sword()));
  nanommo::items::Item& horse = content->items.by_id[37];
  horse.set_id(37);
  horse.set_name("Horse");
  horse.mutable_equip()->set_slot(nanommo::items::SLOT_MOUNT);
  horse.mutable_mount()->set_run(6.0f);
  nanommo::World world(1, nanommo::Terrain(), content);
  world.Join(1, {});
  EXPECT_EQ(world.Ride(1).message(), "You have no mount to ride.");
  ASSERT_TRUE(world.GiveItem(1, "Horse", 1).ok());
  ASSERT_TRUE(world.bags()
                  .Move(1, nanommo::InBag(0),
                        nanommo::Worn(nanommo::items::SLOT_MOUNT), 0)
                  .ok());
  ASSERT_TRUE(world.Ride(1).ok());
  world.SetInput(1, 0.0f, 0.0f, false, true);
  world.Step(kTick);
  world.Step(kTick);
  EXPECT_TRUE(world.players().at(1).riding);

  world.Pick(1, world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(),
                                               1.0f, 0.0f)));
  world.SetInput(1, 0.0f, 0.0f, false, true);
  world.Step(kTick);
  world.Step(kTick);
  EXPECT_FALSE(world.players().at(1).riding);
}

TEST(World, KeepsTheGoldOfAPlayerWithNoRoomForWhatTheyBuy) {
  nanommo::ItemTable items = nanommo::testing::Sword();
  items.by_id.at(1).set_name("Sword");
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(std::move(items)));
  const uint32_t merchant = world.Spawn(
      nanommo::Npc{.name = "Merchant", .x = 1.0f, .sells = {{1, 10}}});
  world.Join(1, {});
  const uint32_t slots = nanommo::Inventory::kBagSlots;
  ASSERT_TRUE(world.GiveGold(1, 10 * (slots + 1)).ok());
  for (uint32_t bought = 0; bought < slots; ++bought) {
    ASSERT_TRUE(world.townsfolk().Buy(1, merchant, 1).ok());
  }
  EXPECT_EQ(world.townsfolk().Buy(1, merchant, 1).message(),
            "Your bag is full. Make room for a Sword first.");
  EXPECT_EQ(world.players().at(1).inventory.gold(), 10u);
}

TEST(World, SwearsPlayersToAHeraldsFactionForGood) {
  nanommo::Content content = *nanommo::testing::With(nanommo::testing::Sword());
  content.factions = *nanommo::ParseFactions(R"pb(
    factions { id: 1 name: "Concordia" color: 0x4A90E2FF herald: 7 }
    factions { id: 2 name: "Fortuna" color: 0xE8C547FF herald: 8 }
  )pb");
  nanommo::World world(
      1, nanommo::Terrain(),
      std::make_shared<const nanommo::Content>(std::move(content)));
  const uint32_t concordia = world.Spawn(
      nanommo::Npc{.name = "Herald of Concordia", .kind = 7, .x = 2.5f});
  const uint32_t fortuna = world.Spawn(
      nanommo::Npc{.name = "Herald of Fortuna", .kind = 8, .x = -2.5f});
  const uint32_t guard =
      world.Spawn(nanommo::Npc{.name = "Guard", .kind = 1, .z = 2.0f});
  world.Join(1, {});
  world.Join(2, {.x = -4.0f});

  EXPECT_EQ(world.townsfolk().Enlist(1, guard).message(),
            "Nobody here swears players to a faction.");
  EXPECT_EQ(world.townsfolk().Enlist(1, 99).message(),
            "Nobody here swears players to a faction.");
  EXPECT_EQ(world.townsfolk().Enlist(2, concordia).message(),
            "You're too far away to talk to the Herald of Concordia.");
  EXPECT_EQ(world.players().at(1).faction, 0u);
  EXPECT_EQ(world.players().at(2).faction, 0u);

  ASSERT_TRUE(world.townsfolk().Enlist(1, concordia).ok());
  EXPECT_EQ(world.players().at(1).faction, 1u);
  const std::vector<nanommo::Notice> notices = world.TakeNotices();
  ASSERT_EQ(notices.size(), 1u);
  EXPECT_EQ(notices[0].player, 1u);
  EXPECT_EQ(notices[0].text, "You've joined Concordia.");

  EXPECT_EQ(world.townsfolk().Enlist(1, concordia).message(),
            "You're sworn to Concordia already.");
  EXPECT_EQ(world.townsfolk().Enlist(1, fortuna).message(),
            "You're sworn to Concordia already.");
  EXPECT_EQ(world.players().at(1).faction, 1u);
  EXPECT_TRUE(world.TakeNotices().empty());

  ASSERT_TRUE(world.townsfolk().Enlist(2, fortuna).ok());
  EXPECT_EQ(world.players().at(2).faction, 2u);

  world.Leave(1);
  world.Join(1, {.faction = 1});
  EXPECT_EQ(world.players().at(1).faction, 1u);
  EXPECT_EQ(world.townsfolk().Enlist(1, fortuna).message(),
            "You're sworn to Concordia already.");
}

TEST(World, AHeraldSendsTheirOwnToCampusMartius) {
  nanommo::Content content = *nanommo::testing::With(nanommo::testing::Sword());
  content.factions = *nanommo::ParseFactions(R"pb(
    factions { id: 1 name: "Concordia" color: 0x4A90E2FF herald: 7 }
    factions { id: 2 name: "Fortuna" color: 0xE8C547FF herald: 8 }
  )pb");
  nanommo::World world(
      1, nanommo::Terrain(),
      std::make_shared<const nanommo::Content>(std::move(content)));
  const uint32_t concordia = world.Spawn(
      nanommo::Npc{.name = "Herald of Concordia", .kind = 7, .x = 2.5f});
  const uint32_t guard =
      world.Spawn(nanommo::Npc{.name = "Guard", .kind = 1, .z = 2.0f});
  world.Join(1, {.faction = 1});
  world.Join(2, {.faction = 2, .x = 1.0f});
  world.Join(3, {.x = 1.5f});
  world.Join(4, {.faction = 1, .x = -4.0f});

  EXPECT_TRUE(world.townsfolk().MayMarch(1, concordia).ok());
  EXPECT_EQ(world.townsfolk().MayMarch(2, concordia).message(),
            "Only those sworn to Concordia go to Campus Martius with the "
            "Herald of Concordia.");
  EXPECT_EQ(world.townsfolk().MayMarch(3, concordia).message(),
            "Only those sworn to Concordia go to Campus Martius with the "
            "Herald of Concordia.");
  EXPECT_EQ(world.townsfolk().MayMarch(4, concordia).message(),
            "You're too far away to talk to the Herald of Concordia.");
  EXPECT_EQ(world.townsfolk().MayMarch(1, guard).message(),
            "Nobody here sends players to Campus Martius.");
}

TEST(World, PlayersComeBackAtTheirBaseInCampusMartius) {
  nanommo::Content content;
  content.campus = *nanommo::ParseCampus(R"pb(
    openings { hour: 19 }
    minutes: 30
    bases { faction: 1 x: 0 z: -4 }
  )pb");
  nanommo::World world(
      1, nanommo::Terrain(),
      std::make_shared<const nanommo::Content>(std::move(content)));
  world.Join(1, {.faction = 1,
                 .x = 2.0f,
                 .motion = nanommo::Motion::kDead,
                 .land = nanommo::BattleLand()});
  world.Join(2, {.faction = 1, .x = 2.0f, .motion = nanommo::Motion::kDead});

  world.Respawn(1);
  world.Respawn(2);
  EXPECT_EQ(world.players().at(1).x, 0.0f);
  EXPECT_EQ(world.players().at(1).z, -4.0f);
  EXPECT_EQ(world.players().at(1).health, 100);
  EXPECT_EQ(world.players().at(2).z, 0.0f);
}

TEST(World, ABattleGivesItsPlayersOneLevel) {
  nanommo::Content content;
  content.campus = *nanommo::ParseCampus(R"pb(
    openings { hour: 19 }
    minutes: 30
    level: 20
    bases { faction: 1 x: 0 z: -4 }
  )pb");
  nanommo::World world(
      1, nanommo::Terrain(),
      std::make_shared<const nanommo::Content>(std::move(content)));
  world.Join(1, {.experience = 100000, .land = nanommo::BattleLand()});
  world.Join(2, {.health = 30, .land = nanommo::BattleLand()});
  world.Join(3, {.experience = 100000});
  const nanommo::Player& veteran = world.players().at(1);
  const nanommo::Player& novice = world.players().at(2);
  const nanommo::Player& away = world.players().at(3);
  EXPECT_EQ(nanommo::MaxHealthOf(veteran), nanommo::MaxHealth(20));
  EXPECT_EQ(nanommo::MaxHealthOf(novice), nanommo::MaxHealth(20));
  EXPECT_EQ(novice.health, nanommo::MaxHealth(20));
  EXPECT_EQ(nanommo::FightingLevel(veteran), 20);
  EXPECT_GT(nanommo::FightingLevel(away), 20);
  EXPECT_EQ(nanommo::HealthOffTheField(novice, novice.health / 2), 50);
  EXPECT_EQ(nanommo::HealthOffTheField(veteran, veteran.health), away.health);
}

TEST(World, TellsAPlayerWhichMonsterKilledThem) {
  nanommo::Content content;
  content.monsters.kinds = {{1, nanommo::testing::Skeleton()}};
  nanommo::World world(
      1, nanommo::Terrain(),
      std::make_shared<const nanommo::Content>(std::move(content)));
  world.Join(1, {.x = 2.0f, .health = 5});
  world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 3.0f, 0.0f));
  RunOneSecond(world);
  RunOneSecond(world);
  ASSERT_EQ(world.players().at(1).motion, nanommo::Motion::kDead);

  const std::vector<nanommo::Event> events = world.TakeEvents();
  const auto death = std::ranges::find(events, nanommo::Event::Kind::kDeath,
                                       &nanommo::Event::kind);
  ASSERT_NE(death, events.end());
  EXPECT_EQ(death->monster, 1u);
  EXPECT_EQ(death->cause.english, "You were slain by the Skeleton.");
}

TEST(World, MonstersKillPlayersWhoComeBackInTheMiddleWhenTheyAsk) {
  nanommo::World world;
  world.Join(1, {.x = 2.0f});
  world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 3.0f, 0.0f));

  for (int second = 0; second < 18; ++second) {
    RunOneSecond(world);
  }
  EXPECT_EQ(world.players().at(1).health, 0);
  EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kDead);

  world.Respawn(1);
  for (int second = 0; second < nanommo::World::kRespawnTime.count();
       ++second) {
    RunOneSecond(world);
  }
  EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kDead);
  EXPECT_EQ(world.players().at(1).respawn, std::chrono::nanoseconds::zero());

  world.Respawn(1);
  const nanommo::Player& player = world.players().at(1);
  EXPECT_NE(player.motion, nanommo::Motion::kDead);
  EXPECT_EQ(player.x, 0.0f);
  EXPECT_EQ(player.health, 100);
}

namespace {
nanommo::monsters::Kind Slammer(
    nanommo::monsters::Shape shape = nanommo::monsters::CIRCLE) {
  nanommo::monsters::Kind kind = nanommo::testing::Skeleton();
  nanommo::monsters::Skill& slam = *kind.add_skills();
  slam.set_id(1);
  slam.set_name("Slam");
  slam.set_shape(shape);
  slam.set_size(3.0f);
  slam.set_arc(90.0f);
  slam.set_telegraph_ms(2000);
  slam.set_damage(30);
  slam.set_cooldown_ms(10000);
  slam.set_range(1.5f);
  return kind;
}

void UntilItLands(nanommo::World& world, uint32_t monster) {
  while (world.monsters().at(monster).motion == nanommo::Motion::kSkill) {
    world.Step(kTick);
  }
}

int AfterTheSlam(std::chrono::milliseconds walking) {
  nanommo::World world;
  world.Join(1, {.x = 1.0f});
  const uint32_t slammer =
      world.Spawn(nanommo::MonsterOf(Slammer(), 0.0f, 0.0f));
  world.Step(kTick);
  world.SetInput(1, 1.0f, 0.0f, false);
  for (auto walked = std::chrono::milliseconds::zero(); walked < walking;
       walked += kTick) {
    world.Step(kTick);
  }
  world.SetInput(1, 0.0f, 0.0f, false);
  UntilItLands(world, slammer);
  return world.players().at(1).health;
}

}  // namespace

TEST(World, AMonsterTelegraphsItsSkillBeforeItLands) {
  nanommo::World world;
  world.Join(1, {.x = 1.4f});
  const uint32_t id = world.Spawn(nanommo::MonsterOf(Slammer(), 0.0f, 0.0f));
  const nanommo::Monster& monster = world.monsters().at(id);

  world.Step(kTick);
  EXPECT_EQ(monster.motion, nanommo::Motion::kSkill);
  EXPECT_EQ(monster.casting.id(), 1u);
  EXPECT_EQ(nanommo::ToProtocol(id, monster).skill(), 1u);
  EXPECT_EQ(nanommo::ToProtocol(id, monster).lands_in(), 2000u);

  RunOneSecond(world);
  EXPECT_EQ(nanommo::ToProtocol(id, monster).lands_in(), 1000u);
  for (int tick = 1; tick < 20; ++tick) {
    world.Step(kTick);
  }
  EXPECT_EQ(monster.motion, nanommo::Motion::kSkill);
  EXPECT_EQ(monster.x, 0.0f);
  EXPECT_EQ(world.players().at(1).health, 100);

  world.Step(kTick);
  EXPECT_NE(monster.motion, nanommo::Motion::kSkill);
  EXPECT_EQ(nanommo::ToProtocol(id, monster).skill(), 0u);
  EXPECT_EQ(world.players().at(1).health, 100 - 30);
}

TEST(World, StepOutOfTheCircleAndItMisses) {
  EXPECT_EQ(AfterTheSlam(std::chrono::milliseconds(1500)), 100);
}

TEST(World, StayInTheCircleAndItHits) {
  EXPECT_EQ(AfterTheSlam(std::chrono::milliseconds(0)), 100 - 30);
  EXPECT_EQ(AfterTheSlam(std::chrono::milliseconds(500)), 100 - 30);
}

TEST(World, TheConeHitsWhoIsInFrontAndNotBehind) {
  nanommo::World world;
  world.Join(1, {.z = 1.0f});
  world.Join(2, {.z = -1.2f});
  world.Join(3, {.x = 1.5f});
  const uint32_t sweeper = world.Spawn(
      nanommo::MonsterOf(Slammer(nanommo::monsters::CONE), 0.0f, 0.0f));

  world.Step(kTick);
  UntilItLands(world, sweeper);
  EXPECT_EQ(world.players().at(1).health, 100 - 30);
  EXPECT_EQ(world.players().at(2).health, 100);
  EXPECT_EQ(world.players().at(3).health, 100);
}

TEST(World, ASkillLandsWhereItWasAimed) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword(),
                                              nanommo::testing::Kick()));
  world.Join(1, {.x = 1.0f, .experience = 100, .skills = {1}});
  const uint32_t slammer =
      world.Spawn(nanommo::MonsterOf(Slammer(), 0.0f, 0.0f));
  world.Step(kTick);

  world.Pick(1, slammer);
  world.UseSkill(1, 1);
  RunOneSecond(world);
  EXPECT_EQ(world.monsters().at(slammer).x, -1.5f);
  UntilItLands(world, slammer);
  EXPECT_EQ(world.players().at(1).health, 120 - 30);
}

TEST(World, ThrowingAMonsterUpCallsOffItsSkill) {
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Sword(),
                             *nanommo::ParseSkills(R"pb(
                               skills {
                                 id: 1
                                 name: "Launch"
                                 level: 1
                                 effect {
                                   cast_ms: 600
                                   reach: 2
                                   damage: 1
                                   blows { at_ms: 100 lift: 1.5 }
                                 }
                               }
                             )pb")));
  world.Join(1, {.x = 1.0f, .skills = {1}});
  const uint32_t slammer =
      world.Spawn(nanommo::MonsterOf(Slammer(), 0.0f, 0.0f));
  world.Step(kTick);

  world.Pick(1, slammer);
  world.UseSkill(1, 1);
  for (int tick = 0; tick < 3; ++tick) {
    world.Step(kTick);
  }
  const nanommo::Monster& monster = world.monsters().at(slammer);
  EXPECT_GT(monster.height, 0.0f);
  EXPECT_NE(monster.motion, nanommo::Motion::kSkill);
  EXPECT_TRUE(monster.cooldowns.contains(1));
}

TEST(World, ASkillWaitsForItsCooldown) {
  nanommo::World world;
  world.Join(1, {.x = 1.0f});
  const uint32_t slammer =
      world.Spawn(nanommo::MonsterOf(Slammer(), 0.0f, 0.0f));

  std::vector<int> slams;
  bool slamming = false;
  for (int tick = 0; tick < 12 * 20; ++tick) {
    world.Step(kTick);
    const bool now =
        world.monsters().at(slammer).motion == nanommo::Motion::kSkill;
    if (now && !slamming) {
      slams.push_back(tick);
    }
    slamming = now;
  }
  ASSERT_EQ(slams.size(), 2u);
  EXPECT_GE((slams[1] - slams[0]) * kTick, std::chrono::seconds(10));
  EXPECT_GT(world.players().at(1).health, 0);
}

namespace {
constexpr uint32_t kBone = 3;
constexpr uint32_t kCap = 4;
constexpr uint32_t kBlade = 5;

nanommo::items::Stack One(uint32_t item) {
  nanommo::items::Stack stack;
  stack.set_item(item);
  stack.set_count(1);
  return stack;
}

nanommo::Player With(uint32_t item, bool worn = false) {
  const nanommo::ItemTable gear = nanommo::testing::Gear();
  nanommo::Player player;
  if (worn) {
    player.inventory.Wear(gear, One(item));
  } else {
    player.inventory.Add(gear, One(item));
  }
  return player;
}

}  // namespace

TEST(World, GivesEachNewPlayerTheKitOnce) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear()));
  world.Join(1, {});
  const nanommo::Player& player = world.players().at(1);
  EXPECT_EQ(nanommo::MainHandOf(player), 1u);
  ASSERT_NE(player.inventory.At(nanommo::InBag(0)), nullptr);
  EXPECT_EQ(player.inventory.At(nanommo::InBag(0))->count(), 3u);

  nanommo::Player through = world.players().at(1);
  world.Leave(1);
  world.Join(1, through);
  EXPECT_EQ(world.players().at(1).inventory.items().bag_size(), 1);
  ASSERT_TRUE(world.bags().Destroy(1, nanommo::InBag(0)).ok());
  ASSERT_TRUE(world.bags()
                  .Destroy(1, nanommo::Worn(nanommo::items::SLOT_MAIN_HAND))
                  .ok());
  through = world.players().at(1);
  world.Leave(1);
  world.Join(1, through);
  EXPECT_EQ(world.players().at(1).inventory.items().bag_size(), 0);
  EXPECT_EQ(nanommo::MainHandOf(world.players().at(1)), 0u);
}

TEST(World, DropsAnItemOnTheGroundForWhoeverPicksItUpOnceItsSaved) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear()));
  nanommo::items::Stack blade = One(kBlade);
  blade.set_serial(7);
  nanommo::items::Modifier* roll = blade.add_rolls();
  roll->set_stat(nanommo::items::STAT_DAMAGE);
  roll->set_amount(3);
  nanommo::Player alice;
  alice.inventory.Add(nanommo::testing::Gear(), blade);
  world.Join(1, alice);
  nanommo::Player maria = With(kBone);
  maria.x = 2.0f;
  world.Join(2, maria);
  nanommo::Player away = With(kBone);
  away.x = 5.0f;
  world.Join(3, away);

  ASSERT_TRUE(world.bags().Drop(1, nanommo::InBag(0)).ok());
  EXPECT_EQ(world.players().at(1).inventory.At(nanommo::InBag(0)), nullptr);
  const std::vector<nanommo::protocol::GroundItem> ground =
      world.bags().Near(1);
  ASSERT_EQ(ground.size(), 1u);
  EXPECT_EQ(ground[0].stack().item(), kBlade);
  EXPECT_EQ(ground[0].x_cm(), world.players().at(1).x.centimetres());
  EXPECT_EQ(ground[0].z_cm(), world.players().at(1).z.centimetres());

  EXPECT_EQ(world.bags().PickUp(2, ground[0].id()).code(),
            absl::StatusCode::kNotFound);
  world.bags().drops().Saved(1);
  EXPECT_EQ(world.bags().PickUp(3, ground[0].id()).code(),
            absl::StatusCode::kOutOfRange);
  EXPECT_EQ(world.bags().Near(1).size(), 1u);

  ASSERT_TRUE(world.bags().PickUp(2, ground[0].id()).ok());
  EXPECT_TRUE(world.bags().Near(1).empty());
  const nanommo::items::Stack* picked =
      world.players().at(2).inventory.At(nanommo::InBag(1));
  ASSERT_NE(picked, nullptr);
  EXPECT_EQ(picked->item(), kBlade);
  EXPECT_EQ(picked->serial(), 7u);
  ASSERT_EQ(picked->rolls_size(), 1);
  EXPECT_EQ(picked->rolls(0).amount(), 3);
  EXPECT_EQ(world.bags().PickUp(2, ground[0].id()).code(),
            absl::StatusCode::kNotFound);
}

TEST(World, LeavesOnTheGroundWhatDoesntFitInTheBag) {
  constexpr uint32_t kPotion = 2;
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear()));
  nanommo::items::Stack potions = One(kPotion);
  potions.set_count(5);
  nanommo::Player alice;
  alice.inventory.Add(nanommo::testing::Gear(), potions);
  potions.set_count(8);
  nanommo::Player maria;
  maria.inventory.Add(nanommo::testing::Gear(), potions);
  for (uint32_t slot = 1; slot < nanommo::kBagSlots; ++slot) {
    maria.inventory.Add(nanommo::testing::Gear(), One(kCap));
  }
  world.Join(1, alice);
  world.Join(2, maria);

  ASSERT_TRUE(world.bags().Drop(1, nanommo::InBag(0)).ok());
  world.bags().drops().Saved(1);
  const uint32_t ground = world.bags().Near(2).at(0).id();
  EXPECT_EQ(world.bags().PickUp(2, ground).message(),
            "Your bag is full, so you left 3 Potions behind.");
  EXPECT_EQ(world.players().at(2).inventory.At(nanommo::InBag(0))->count(),
            10u);
  ASSERT_EQ(world.bags().Near(2).size(), 1u);
  EXPECT_EQ(world.bags().Near(2)[0].stack().count(), 3u);
  EXPECT_EQ(world.bags().PickUp(2, ground).code(),
            absl::StatusCode::kResourceExhausted);
}

TEST(World, WhatsOnTheGroundIsGoneAfterFiveMinutes) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear()));
  world.Join(1, With(kBone));
  ASSERT_TRUE(world.bags().Drop(1, nanommo::InBag(0)).ok());

  for (int second = 1; second < 5 * 60; ++second) {
    RunOneSecond(world);
  }
  EXPECT_EQ(world.bags().Near(1).size(), 1u);
  RunOneSecond(world);
  EXPECT_TRUE(world.bags().Near(1).empty());
}

TEST(World, SaysWhatEachPlayerWears) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear()));
  world.Join(1, With(kCap, true));
  world.Join(2, With(kCap));

  EXPECT_EQ(nanommo::WornOf(world.players().at(1)),
            std::vector<uint32_t>{kCap});
  EXPECT_TRUE(nanommo::WornOf(world.players().at(2)).empty());
  ASSERT_TRUE(
      world.bags()
          .Move(2, nanommo::InBag(0), nanommo::Worn(nanommo::items::SLOT_HEAD))
          .ok());
  EXPECT_EQ(nanommo::WornOf(world.players().at(2)),
            std::vector<uint32_t>{kCap});
}

TEST(World, FightsWithWhatTheyWear) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear()));
  nanommo::items::Stack blade = One(kBlade);
  nanommo::items::Modifier* roll = blade.add_rolls();
  roll->set_stat(nanommo::items::STAT_DAMAGE);
  roll->set_amount(3);
  nanommo::Player alice;
  alice.inventory.Add(nanommo::testing::Gear(), blade);
  world.Join(1, alice);
  ASSERT_TRUE(world.bags()
                  .Move(1, nanommo::InBag(0),
                        nanommo::Worn(nanommo::items::SLOT_MAIN_HAND))
                  .ok());
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f));

  world.Pick(1, skeleton);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  RunOneSecond(world);
  EXPECT_EQ(world.monsters().at(skeleton).health, 50 - 24);
}

TEST(World, ASecondSwordInTheOffHandAddsHalfItsDamage) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear()));
  world.Join(1, {});
  ASSERT_TRUE(world.GiveItem(1, "Sword", 1).ok());
  ASSERT_TRUE(world.bags()
                  .Move(1, nanommo::InBag(1),
                        nanommo::Worn(nanommo::items::SLOT_OFF_HAND))
                  .ok());
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f));

  world.Pick(1, skeleton);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  RunOneSecond(world);
  EXPECT_EQ(world.monsters().at(skeleton).health, 50 - 22);
}

TEST(World, SwingsOnlyWithAWeaponInHand) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear()));
  world.Join(1, With(kBone));
  world.Join(2, {.z = 0.5f});
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f));

  world.Pick(1, skeleton);
  world.Pick(2, skeleton);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  world.SetInput(2, 0.0f, 0.0f, false, true);
  world.Step(kTick);
  EXPECT_NE(world.players().at(1).motion, nanommo::Motion::kSkill);
  EXPECT_EQ(world.players().at(2).motion, nanommo::Motion::kSkill);

  ASSERT_TRUE(world.bags()
                  .Move(2, nanommo::Worn(nanommo::items::SLOT_MAIN_HAND),
                        nanommo::InBag(5))
                  .ok());
  EXPECT_NE(world.players().at(2).motion, nanommo::Motion::kSkill);
  RunOneSecond(world);
  EXPECT_EQ(world.monsters().at(skeleton).health, 50);
}

TEST(World, PuttingTheWeaponAwayAfterItsBlowDoesntSwingSooner) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear()));
  world.Join(1, {.z = 0.5f});
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f));
  world.Pick(1, skeleton);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  world.Step(kTick);
  ASSERT_EQ(world.players().at(1).casts, 1u);
  for (int tick = 0; tick < 40 && world.monsters().at(skeleton).health == 50;
       ++tick) {
    world.Step(kTick);
  }
  ASSERT_LT(world.monsters().at(skeleton).health, 50);

  ASSERT_TRUE(world.bags()
                  .Move(1, nanommo::Worn(nanommo::items::SLOT_MAIN_HAND),
                        nanommo::InBag(5))
                  .ok());
  world.Step(kTick);
  ASSERT_TRUE(world.bags()
                  .Move(1, nanommo::InBag(5),
                        nanommo::Worn(nanommo::items::SLOT_MAIN_HAND))
                  .ok());
  world.Step(kTick);
  EXPECT_EQ(world.players().at(1).motion, nanommo::Motion::kSkill);
  EXPECT_EQ(world.players().at(1).casts, 1u);
}

TEST(World, ArmourTakesTheBlowsAndHealthComesWithIt) {
  const auto fight = [](nanommo::Player player) {
    nanommo::World world(1, nanommo::Terrain(),
                         nanommo::testing::With(nanommo::testing::Gear()));
    player.x = 2.0f;
    world.Join(1, player);
    world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 3.0f, 0.0f));
    for (int second = 0; second < 4; ++second) {
      RunOneSecond(world);
    }
    return world.players().at(1).health;
  };
  const int capped = fight(With(kCap, true));
  const int bare = fight(With(kBone));
  EXPECT_LT(capped, 110);
  EXPECT_EQ((110 - capped) % 3, 0);
  EXPECT_EQ((110 - capped) / 3, (100 - bare) / 5);

  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear()));
  world.Join(1, With(kCap, true));
  EXPECT_EQ(world.players().at(1).health, 110);
  EXPECT_EQ(nanommo::MaxHealthOf(world.players().at(1)), 110);
  ASSERT_TRUE(
      world.bags()
          .Move(1, nanommo::Worn(nanommo::items::SLOT_HEAD), nanommo::InBag(1))
          .ok());
  EXPECT_EQ(world.players().at(1).health, 100);
}

TEST(World, UsesWhatsInTheBagOnceItsCooledDown) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear()));
  world.Join(1, {.health = 50});
  world.Join(2, With(kBone));
  const auto potions = [&world] {
    return world.players().at(1).inventory.At(nanommo::InBag(0))->count();
  };

  ASSERT_TRUE(world.bags().Use(1, 0).ok());
  EXPECT_EQ(world.players().at(1).health, 90);
  EXPECT_EQ(potions(), 2u);
  EXPECT_EQ(world.bags().Use(1, 0).message(),
            "You can use another Potion in 10 s.");
  for (int second = 0; second < 10; ++second) {
    RunOneSecond(world);
  }
  ASSERT_TRUE(world.bags().Use(1, 0).ok());
  EXPECT_EQ(world.players().at(1).health, 100);
  EXPECT_EQ(potions(), 1u);
  for (int second = 0; second < 10; ++second) {
    RunOneSecond(world);
  }
  EXPECT_EQ(world.bags().Use(1, 0).message(), "You're at full health already.");
  EXPECT_EQ(potions(), 1u);

  EXPECT_EQ(world.bags().Use(1, 5).message(), "There's nothing there.");
  EXPECT_EQ(world.bags().Use(2, 0).message(), "You can't use the Bone.");
}

namespace {
nanommo::MonsterTable Looted() {
  nanommo::monsters::Kind kind = nanommo::testing::Skeleton();
  kind.set_max_health(10);
  nanommo::monsters::Drop* bones = kind.add_loot();
  bones->set_item(kBone);
  bones->set_chance(1.0f);
  bones->set_min(2);
  bones->set_max(2);
  nanommo::monsters::Drop* blade = kind.add_loot();
  blade->set_item(kBlade);
  blade->set_chance(1.0f);
  return {.kinds = {{1, kind}}};
}

std::vector<const nanommo::Dropped*> OnTheGround(const nanommo::World& world) {
  std::vector<const nanommo::Dropped*> dropped;
  for (const auto& [id, drop] : world.bags().drops().all()) {
    dropped.push_back(&drop);
  }
  return dropped;
}

void Kill(nanommo::World& world, uint32_t id) {
  nanommo::monsters::Kind kind = Looted().kinds.at(1);
  world.Pick(id, world.Spawn(nanommo::MonsterOf(kind, 1.0f, 0.0f)));
  world.SetInput(id, 0.0f, 0.0f, false, true);
  RunOneSecond(world);
  world.SetInput(id, 0.0f, 0.0f, false);
}

}  // namespace

TEST(World, LeavesWhatAMonsterDropsOnTheGroundForItsKiller) {
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Gear(), {}, Looted()));
  world.Join(1, {});
  Kill(world, 1);

  const nanommo::Inventory& bag = world.players().at(1).inventory;
  EXPECT_EQ(bag.At(nanommo::InBag(1)), nullptr);
  const std::vector<nanommo::protocol::GroundItem> ground =
      world.bags().Near(1);
  ASSERT_EQ(ground.size(), 2u);
  EXPECT_EQ(ground[0].stack().item(), kBone);
  EXPECT_EQ(ground[0].stack().count(), 2u);
  EXPECT_EQ(ground[1].stack().item(), kBlade);
  for (const nanommo::protocol::GroundItem& item : ground) {
    EXPECT_EQ(item.owner(), 1u);
    EXPECT_LT(std::hypot(item.x_cm() - 100, item.z_cm()), 100);
  }
  EXPECT_GT(std::hypot(ground[0].x_cm() - ground[1].x_cm(),
                       ground[0].z_cm() - ground[1].z_cm()),
            40);

  ASSERT_TRUE(world.bags().PickUp(1, ground[0].id()).ok());
  EXPECT_EQ(world.bags().Near(1).size(), 1u);
  ASSERT_TRUE(world.bags().PickUp(1, ground[1].id()).ok());
  EXPECT_TRUE(world.bags().Near(1).empty());
  ASSERT_NE(bag.At(nanommo::InBag(1)), nullptr);
  EXPECT_EQ(bag.At(nanommo::InBag(1))->item(), kBone);
  EXPECT_EQ(bag.At(nanommo::InBag(1))->count(), 2u);
  const nanommo::items::Stack* blade = bag.At(nanommo::InBag(2));
  ASSERT_NE(blade, nullptr);
  EXPECT_EQ(blade->item(), kBlade);
  EXPECT_NE(blade->serial(), 0u);
  ASSERT_EQ(blade->rolls_size(), 1);
  EXPECT_EQ(blade->rolls(0).stat(), nanommo::items::STAT_DAMAGE);
  EXPECT_GE(blade->rolls(0).amount(), 2);
  EXPECT_LE(blade->rolls(0).amount(), 4);

  const std::vector<nanommo::Notice> notices = world.TakeNotices();
  ASSERT_EQ(notices.size(), 1u);
  EXPECT_EQ(notices[0].player, 1u);
  EXPECT_EQ(notices[0].text, "The Skeleton dropped 2 Bones and a Blade.");
  EXPECT_TRUE(world.TakeNotices().empty());
}

TEST(World, TakesAllInReachAtOnce) {
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Gear(), {}, Looted()));
  world.Join(1, {});
  Kill(world, 1);
  nanommo::Dropped far{.at = {.x = nanommo::kGatherReach + 0.1f},
                       .expires = std::chrono::hours(1)};
  far.stack = One(kCap);
  const uint32_t beyond = world.bags().drops().Add(far);

  ASSERT_TRUE(world.bags().PickUpAll(1).ok());
  ASSERT_EQ(world.bags().drops().all().size(), 1u);
  EXPECT_NE(world.bags().drops().Find(beyond), nullptr);
  EXPECT_NE(world.players().at(1).inventory.At(nanommo::InBag(2)), nullptr);
  EXPECT_EQ(world.bags().PickUpAll(1).message(), "There's nothing there.");
}

TEST(World, KeepsADropForItsOwnerForAMinute) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear()));
  world.Join(1, {});
  world.Join(2, {});
  nanommo::Dropped dropped{.owner = 1, .expires = std::chrono::hours(1)};
  dropped.stack = One(kBone);
  const uint32_t first = world.bags().drops().Add(dropped);
  const uint32_t second = world.bags().drops().Add(dropped);

  EXPECT_EQ(world.bags().PickUp(2, first).message(),
            "Somebody else earned that. Others can take it in a minute.");
  EXPECT_EQ(world.bags().PickUpAll(2).code(),
            absl::StatusCode::kPermissionDenied);
  EXPECT_TRUE(world.bags().PickUp(1, first).ok());
  for (int second = 1; second < nanommo::kOwnersTime.count(); ++second) {
    RunOneSecond(world);
  }
  EXPECT_EQ(world.bags().PickUp(2, second).message(),
            "Somebody else earned that. Others can take it in 1 second.");
  RunOneSecond(world);
  EXPECT_TRUE(world.bags().PickUp(2, second).ok());
}

TEST(World, GivesADropToOneOfTwoTakers) {
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Gear(), {}, Looted()));
  world.Join(1, {});
  world.Join(2, {});
  nanommo::Dropped dropped{.expires = std::chrono::hours(1)};
  dropped.stack = One(kBlade);
  dropped.stack.set_serial(7);
  const uint32_t blade = world.bags().drops().Add(dropped);

  EXPECT_TRUE(world.bags().PickUp(2, blade).ok());
  EXPECT_EQ(world.bags().PickUp(1, blade).code(), absl::StatusCode::kNotFound);
  int blades = 0;
  for (const auto& [id, player] : world.players()) {
    for (const auto& [slot, stack] : player.inventory.items().bag()) {
      blades += stack.serial() == 7 ? 1 : 0;
    }
  }
  EXPECT_EQ(blades, 1);
}

TEST(World, TheDeadPickNothingUp) {
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Gear(), {}, Looted()));
  world.Join(1, {});
  Kill(world, 1);
  const uint32_t bones = world.bags().Near(1).at(0).id();
  nanommo::Player dead = world.players().at(1);
  dead.motion = nanommo::Motion::kDead;
  nanommo::Player alive = world.players().at(1);
  world.Leave(1);
  world.Join(1, dead);
  EXPECT_EQ(world.bags().PickUp(1, bones).message(),
            "You can't, while you're dead.");
  EXPECT_EQ(world.bags().PickUpAll(1).message(),
            "You can't, while you're dead.");
  world.Leave(1);
  world.Join(1, alive);
  EXPECT_TRUE(world.bags().PickUp(1, bones).ok());
  EXPECT_TRUE(world.bags().PickUpAll(1).ok());
}

TEST(World, WhatAMonsterDroppedIsGoneAfterThreeMinutes) {
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Gear(), {}, Looted()));
  world.Join(1, {});
  Kill(world, 1);
  // It died within the first second.
  for (int second = 1; second < 3 * 60; ++second) {
    RunOneSecond(world);
  }
  EXPECT_EQ(OnTheGround(world).size(), 2u);
  RunOneSecond(world);
  EXPECT_TRUE(OnTheGround(world).empty());
}

TEST(World, EachItemHasASerialOfItsOwn) {
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Gear(), {}, Looted()));
  const auto serial = [&](uint32_t id, const nanommo::protocol::Place& place) {
    const nanommo::items::Stack* stack =
        world.players().at(id).inventory.At(place);
    return stack != nullptr ? stack->serial() : uint64_t{0};
  };
  const nanommo::protocol::Place hand =
      nanommo::Worn(nanommo::items::SLOT_MAIN_HAND);
  world.Join(1, {});
  world.Join(2, {});
  std::set<uint64_t> serials = {serial(1, hand), serial(2, hand)};
  EXPECT_EQ(serial(1, nanommo::InBag(0)), 0u);

  Kill(world, 1);
  ASSERT_TRUE(world.bags().PickUpAll(1).ok());
  EXPECT_EQ(serial(1, nanommo::InBag(1)), 0u);
  serials.insert(serial(1, nanommo::InBag(2)));

  const nanommo::Player before = With(1, true);
  world.Join(3, before);
  EXPECT_GT(world.players().at(3).inventory.revision(),
            before.inventory.revision());
  serials.insert(serial(3, hand));
  const nanommo::Player through = world.players().at(3);
  world.Leave(3);
  world.Join(3, through);
  EXPECT_EQ(serial(3, hand), through.inventory.At(hand)->serial());

  EXPECT_EQ(serials.size(), 4u);
  EXPECT_FALSE(serials.contains(0));
}

TEST(World, LeavesOnTheGroundWhatAMonsterDroppedForAFullBag) {
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Gear(), {}, Looted()));
  nanommo::Player alice = With(1, true);
  for (uint32_t slot = 0; slot < nanommo::kBagSlots; ++slot) {
    alice.inventory.Add(nanommo::testing::Gear(), One(kCap));
  }
  world.Join(1, alice);
  Kill(world, 1);

  EXPECT_EQ(world.bags().PickUpAll(1).message(),
            "Your bag is full, so you left 2 Bones and a Blade behind.");
  EXPECT_EQ(OnTheGround(world).size(), 2u);

  ASSERT_TRUE(world.bags().Destroy(1, nanommo::InBag(0)).ok());
  EXPECT_EQ(world.bags().PickUpAll(1).message(),
            "Your bag is full, so you left a Blade behind.");
  ASSERT_EQ(OnTheGround(world).size(), 1u);
  EXPECT_EQ(OnTheGround(world)[0]->stack.item(), kBlade);

  ASSERT_TRUE(world.bags().Destroy(1, nanommo::InBag(1)).ok());
  EXPECT_TRUE(world.bags().PickUpAll(1).ok());
  EXPECT_TRUE(OnTheGround(world).empty());
}

TEST(World, DeliversWhatTheWebshopSoldForItsGold) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear()));
  nanommo::Player alice = With(1, true);
  alice.inventory.AddGold(30);
  for (uint32_t slot = 1; slot < nanommo::kBagSlots; ++slot) {
    alice.inventory.Add(nanommo::testing::Gear(), One(kCap));
  }
  world.Join(1, alice);

  EXPECT_TRUE(world.bags().Deliver(1, kBlade, 1, 20).ok());
  EXPECT_TRUE(absl::IsResourceExhausted(world.bags().Deliver(1, kCap, 1, 5)));
  EXPECT_TRUE(absl::IsFailedPrecondition(world.bags().Deliver(1, kCap, 1, 20)));
}

TEST(World, MonstersDropGold) {
  nanommo::MonsterTable monsters = Looted();
  nanommo::monsters::Gold* gold = monsters.kinds.at(1).mutable_gold();
  gold->set_min(4);
  gold->set_max(9);
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Gear(), {}, monsters));
  world.Join(1, {});
  Kill(world, 1);
  EXPECT_EQ(world.players().at(1).inventory.gold(), 0u);
  ASSERT_EQ(OnTheGround(world).size(), 3u);
  EXPECT_EQ(OnTheGround(world)[2]->stack.item(), 0u);
  ASSERT_TRUE(world.bags().PickUpAll(1).ok());

  const uint32_t carried = world.players().at(1).inventory.gold();
  EXPECT_GE(carried, 4u);
  EXPECT_LE(carried, 9u);
  std::vector<nanommo::Notice> notices = world.TakeNotices();
  ASSERT_EQ(notices.size(), 1u);
  EXPECT_EQ(notices[0].text,
            absl::StrCat("The Skeleton dropped 2 Bones, a Blade and ", carried,
                         " aurei."));
  const nanommo::protocol::Message& dropped = notices[0].message;
  EXPECT_EQ(dropped.text(), "The $0 dropped $1.");
  EXPECT_EQ(dropped.args(0).monster(), 1u);
  EXPECT_EQ(dropped.args(1).phrase().text(), "$0, $1");
  EXPECT_EQ(dropped.args(1).phrase().args(1).phrase().text(), "$0 and $1");
  EXPECT_EQ(dropped.args(1).phrase().args(1).phrase().args(1).phrase().count(),
            carried);

  nanommo::Player full = With(1, true);
  for (uint32_t slot = 0; slot < nanommo::kBagSlots; ++slot) {
    full.inventory.Add(nanommo::testing::Gear(), One(kCap));
  }
  world.Leave(1);
  world.Join(2, full);
  Kill(world, 2);
  EXPECT_EQ(world.bags().PickUpAll(2).message(),
            "Your bag is full, so you left 2 Bones and a Blade behind.");
  EXPECT_GE(world.players().at(2).inventory.gold(), 4u);

  nanommo::Player rich = With(1, true);
  rich.inventory.AddGold(nanommo::Inventory::kMostGold - 1);
  world.Join(3, rich);
  const uint32_t coins =
      world.bags().drops().Add({.gold = 5, .expires = std::chrono::hours(1)});
  EXPECT_EQ(world.bags().PickUp(3, coins).message(),
            "That's more aurei than can be carried.");
  EXPECT_EQ(world.players().at(3).inventory.gold(),
            nanommo::Inventory::kMostGold);
  EXPECT_EQ(world.bags().drops().Find(coins)->gold, 4u);
}

namespace {
void KillAndRest(nanommo::World& world, uint32_t id) {
  Kill(world, id);
  RunOneSecond(world);
}

std::vector<std::string> QuestLines(nanommo::World& world) {
  std::vector<std::string> lines;
  for (const nanommo::Notice& notice : world.TakeNotices()) {
    if (!notice.text.starts_with("The ")) {
      lines.push_back(notice.text);
    }
  }
  return lines;
}

}  // namespace

TEST(World, StopsAnNpcForAPlayerInReach) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword()));
  const uint32_t guard = world.Spawn(nanommo::Npc{
      .name = "Guard",
      .kind = 1,
      .x = 3.0f,
      .round = {{.at = {.x = 3.0f, .z = 2.0f}}, {.at = {.x = 3.0f}}}});
  world.Join(1, {});
  world.Join(2, {.x = -2.0f});
  world.townsfolk().Attend(2, guard);
  world.Step(kTick);
  EXPECT_TRUE(world.townsfolk().all().at(guard).walks);
  world.townsfolk().Attend(1, guard);
  world.Step(kTick);
  EXPECT_FALSE(world.townsfolk().all().at(guard).walks);
  EXPECT_TRUE(world.townsfolk().all().at(guard).news);
  EXPECT_EQ(world.townsfolk().all().at(guard).heeds, 1u);
  world.Step(kTick);
  EXPECT_FALSE(world.townsfolk().all().at(guard).news);
  for (auto time = kTick; time < nanommo::Townsfolk::kStays; time += kTick) {
    world.Step(kTick);
  }
  EXPECT_TRUE(world.townsfolk().all().at(guard).walks);
}

TEST(World, CountsTheKillsForAQuestFromItsGiver) {
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Gear(), {}, Looted(),
                             nanommo::testing::Bones()));
  const uint32_t guard =
      world.Spawn(nanommo::Npc{.name = "Guard", .kind = 1, .x = 3.0f});
  const uint32_t healer =
      world.Spawn(nanommo::Npc{.name = "Healer", .kind = 3, .x = -3.0f});
  world.Join(1, {});
  world.Join(2, {.x = -2.0f});

  EXPECT_EQ(world.quests().Take(1, healer, 1).message(),
            "Nobody here gives that quest.");
  EXPECT_EQ(world.quests().Take(2, guard, 1).message(),
            "You're too far away to talk to the Guard.");
  EXPECT_EQ(world.quests().Take(1, guard, 2).message(),
            "Nobody here gives that quest.");
  ASSERT_TRUE(world.quests().Take(1, guard, 1).ok());
  EXPECT_EQ(world.quests().Take(1, guard, 1).message(),
            "You're on Bones already.");
  EXPECT_EQ(world.players().at(1).quests.at(1), 0u);

  KillAndRest(world, 1);
  EXPECT_EQ(world.players().at(1).quests.at(1), 1u);
  EXPECT_EQ(QuestLines(world),
            std::vector<std::string>{"Bones: 1 of 3 Skeletons killed."});
  KillAndRest(world, 1);
  KillAndRest(world, 1);
  EXPECT_EQ(world.players().at(1).quests.at(1), 3u);
  EXPECT_EQ(QuestLines(world),
            (std::vector<std::string>{"Bones: 2 of 3 Skeletons killed.",
                                      "Bones: 3 of 3 Skeletons killed."}));
  KillAndRest(world, 1);
  EXPECT_EQ(world.players().at(1).quests.at(1), 3u);
  EXPECT_TRUE(QuestLines(world).empty());
}

TEST(World, TurnsAQuestInForItsExperienceAndPrizes) {
  nanommo::Content content = *nanommo::testing::With(
      nanommo::testing::Gear(), {}, Looted(), nanommo::testing::Bones());
  content.npcs = *nanommo::ParseNpcs(R"pb(kinds {
                                            id: 1
                                            name: "Guard"
                                            look { skin: 0xF1C49CFF }
                                          })pb");
  nanommo::World world(
      1, nanommo::Terrain(),
      std::make_shared<const nanommo::Content>(std::move(content)));
  const uint32_t guard =
      world.Spawn(nanommo::Npc{.name = "Guard", .kind = 1, .x = 3.0f});
  world.Join(1, {});
  const auto potions = [&] {
    const nanommo::items::Stack* kit =
        world.players().at(1).inventory.At(nanommo::InBag(0));
    return kit != nullptr ? kit->count() : 0u;
  };

  EXPECT_EQ(world.quests().TurnIn(1, guard, 1).message(),
            "You're not on Bones.");
  ASSERT_TRUE(world.quests().Take(1, guard, 1).ok());
  KillAndRest(world, 1);
  EXPECT_EQ(world.quests().TurnIn(1, guard, 1).message(),
            "Bones asks for 3, and you've killed 1.");
  world.TakeNotices();
  KillAndRest(world, 1);
  KillAndRest(world, 1);
  EXPECT_EQ(QuestLines(world),
            (std::vector<std::string>{
                "Bones: 2 of 3 Skeletons killed.",
                "Bones: 3 of 3 Skeletons killed. Go back to the Guard."}));
  const uint32_t experience = world.players().at(1).experience;

  ASSERT_TRUE(world.quests().TurnIn(1, guard, 1).ok());
  EXPECT_EQ(world.players().at(1).experience, experience + 100);
  EXPECT_EQ(potions(), 5u);
  EXPECT_FALSE(world.players().at(1).quests.contains(1));
  EXPECT_TRUE(world.players().at(1).quests_done.contains(1));
  EXPECT_EQ(QuestLines(world),
            std::vector<std::string>{
                "You've done Bones, for 100 experience and 2 Potions."});
  EXPECT_EQ(world.quests().Take(1, guard, 1).message(),
            "You've done Bones already.");
}

TEST(World, KeepsAQuestWhosePrizesDontFit) {
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Gear(), {}, Looted(),
                             nanommo::testing::Bones()));
  const uint32_t guard =
      world.Spawn(nanommo::Npc{.name = "Guard", .kind = 1, .x = 3.0f});
  nanommo::Player alice = With(1, true);
  for (uint32_t slot = 0; slot < nanommo::kBagSlots; ++slot) {
    alice.inventory.Add(nanommo::testing::Gear(), One(kCap));
  }
  alice.quests[1] = 3;
  world.Join(1, alice);

  EXPECT_EQ(world.quests().TurnIn(1, guard, 1).message(),
            "Your bag is full. Make room for the prizes first.");
  EXPECT_EQ(world.players().at(1).quests.at(1), 3u);
  EXPECT_FALSE(world.players().at(1).quests_done.contains(1));
}

TEST(World, GivesAQuestOnceAnotherSetsTheFlagItNeeds) {
  std::map<uint32_t, nanommo::quests::Quest> quests = nanommo::testing::Bones();
  quests[2] = quests[1];
  quests[2].set_id(2);
  quests[2].add_needs("bones");
  quests[1].add_sets("bones");
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear(), {},
                                              Looted(), std::move(quests)));
  const uint32_t guard =
      world.Spawn(nanommo::Npc{.name = "Guard", .kind = 1, .x = 3.0f});
  nanommo::Player alice = With(1, true);
  alice.quests[1] = 3;
  world.Join(1, alice);

  EXPECT_EQ(world.quests().Take(1, guard, 2).message(),
            "Nobody here gives that quest.");
  ASSERT_TRUE(world.quests().TurnIn(1, guard, 1).ok());
  EXPECT_TRUE(world.quests().Take(1, guard, 2).ok());
}

TEST(World, ClosesTheQuestsThatAnotherRulesOut) {
  std::map<uint32_t, nanommo::quests::Quest> quests = nanommo::testing::Bones();
  quests[2] = quests[1];
  quests[2].set_id(2);
  quests[2].set_name("Bones for Nobody");
  quests[2].add_unless("bones");
  quests[3] = quests[1];
  quests[3].set_id(3);
  quests[1].add_sets("bones");
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear(), {},
                                              Looted(), std::move(quests)));
  const uint32_t guard =
      world.Spawn(nanommo::Npc{.name = "Guard", .kind = 1, .x = 3.0f});
  nanommo::Player alice = With(1, true);
  alice.quests = {{1, 3}, {2, 1}, {3, 1}};
  world.Join(1, alice);

  ASSERT_TRUE(world.quests().TurnIn(1, guard, 1).ok());
  const nanommo::Player& after = world.players().at(1);
  EXPECT_THAT(after.quests, testing::ElementsAre(testing::Pair(3, 1)));
  EXPECT_FALSE(after.quests_done.contains(2));
  EXPECT_EQ(world.quests().Take(1, guard, 2).message(),
            "Nobody here gives that quest.");
}

namespace {

constexpr uint32_t kFaces = 4;

std::shared_ptr<const nanommo::Content> Town() {
  nanommo::Content content = *nanommo::testing::With(
      nanommo::testing::Gear(), {}, Looted(), nanommo::testing::Faces());
  content.npcs = nanommo::testing::Townsfolk();
  return std::make_shared<const nanommo::Content>(std::move(content));
}

struct People {
  uint32_t storyteller;
  uint32_t guard;
  uint32_t healer;
};

People Settle(nanommo::World& world) {
  return {
      .storyteller = world.Spawn(
          nanommo::Npc{.name = "Storyteller", .kind = 5, .x = 1.0f}),
      .guard = world.Spawn(nanommo::Npc{.name = "Guard", .kind = 1, .x = 3.0f}),
      .healer =
          world.Spawn(nanommo::Npc{.name = "Healer", .kind = 3, .x = -3.0f})};
}

}  // namespace

TEST(World, CountsEachPersonOnceForAQuestToMeetThem) {
  nanommo::World world(1, nanommo::Terrain(), Town());
  const People people = Settle(world);
  world.Join(1, {});
  world.Join(2, {.x = -4.0f});

  EXPECT_EQ(world.quests().Hear(1, people.guard, kFaces).message(),
            "There's somebody else to meet first.");
  EXPECT_EQ(world.quests().Hear(2, people.storyteller, kFaces).message(),
            "You're too far away to talk to the Storyteller.");
  ASSERT_TRUE(world.quests().Hear(1, people.storyteller, kFaces).ok());
  EXPECT_EQ(world.quests().Hear(1, people.storyteller, kFaces).message(),
            "You've met the Storyteller already.");
  EXPECT_EQ(world.players().at(1).quests.at(kFaces), 0b001u);
  ASSERT_TRUE(world.quests().Hear(1, people.healer, kFaces).ok());
  EXPECT_EQ(world.players().at(1).quests.at(kFaces), 0b101u);
  EXPECT_EQ(world.quests().TurnIn(1, people.storyteller, kFaces).message(),
            "Faces has 3 people to meet, and you've met 2.");
  ASSERT_TRUE(world.quests().Hear(1, people.guard, kFaces).ok());
  EXPECT_EQ(QuestLines(world),
            (std::vector<std::string>{
                "You've met 1 of 3 for Faces.", "You've met 2 of 3 for Faces.",
                "You've met them all for Faces. Go back to the Storyteller."}));
  EXPECT_EQ(world.players().at(2).quests.at(kFaces), 0u);
}

TEST(World, CountsAPlaceOnceTheyComeNearIt) {
  nanommo::Content content = *Town();
  nanommo::quests::Quest& walk = content.quests.at(kFaces);
  walk.clear_meet();
  for (const float x : {5.0f, -5.0f}) {
    nanommo::quests::Visit& place = *walk.add_visit();
    place.set_land(nanommo::Lands()[0].name);
    place.set_x(x);
    place.set_radius(1.5f);
  }
  nanommo::World world(
      1, nanommo::Terrain(),
      std::make_shared<const nanommo::Content>(std::move(content)));
  const People people = Settle(world);
  world.Join(1, {.x = 3.0f});
  world.Join(2, {.x = -4.0f, .land = 1});
  const auto progress = [&](uint32_t id) {
    world.Step(std::chrono::milliseconds(50));
    return world.players().at(id).quests.at(kFaces);
  };
  EXPECT_EQ(progress(1), 0u);
  EXPECT_EQ(progress(2), 0u);

  nanommo::Player walker = With(1, true);
  walker.quests[kFaces] = 0;
  walker.x = 4.0f;
  world.Join(1, walker);
  EXPECT_EQ(progress(1), 0b01u);
  const uint32_t revision = world.players().at(1).quests_revision;
  EXPECT_EQ(progress(1), 0b01u);
  EXPECT_EQ(world.players().at(1).quests_revision, revision);

  walker.quests[kFaces] = 0b01;
  walker.x = -4.0f;
  world.Join(1, walker);
  EXPECT_EQ(progress(1), 0b11u);
  EXPECT_EQ(QuestLines(world),
            (std::vector<std::string>{
                "You've been to 1 of 2 places for Faces.",
                "You've seen what Faces asks for. Go back to the "
                "Storyteller."}));
  walker.x = 0.0f;
  walker.quests[kFaces] = 0b01;
  world.Join(1, walker);
  EXPECT_EQ(world.quests().TurnIn(1, people.storyteller, kFaces).message(),
            "Faces has 2 places to visit, and you've been to 1.");
}

TEST(World, HearsNobodyOutForAQuestTheyArentIn) {
  nanommo::World world(1, nanommo::Terrain(), Town());
  const People people = Settle(world);
  const uint32_t merchant =
      world.Spawn(nanommo::Npc{.name = "Merchant", .kind = 2, .x = 2.0f});
  world.Join(1, {});

  EXPECT_EQ(world.quests().Hear(1, merchant, kFaces).message(),
            "Nobody here has a word on that quest.");
  EXPECT_EQ(world.quests().Hear(1, people.guard, 9).message(),
            "Nobody here has a word on that quest.");
  ASSERT_TRUE(world.quests().GiveUp(1, kFaces).ok());
  EXPECT_EQ(world.quests().Hear(1, people.storyteller, kFaces).message(),
            "You're not on Faces.");
}

TEST(World, KillsDontCountForAQuestToMeetPeople) {
  nanommo::World world(1, nanommo::Terrain(), Town());
  world.Join(1, {});
  Kill(world, 1);
  EXPECT_EQ(world.players().at(1).quests.at(kFaces), 0u);
  EXPECT_TRUE(QuestLines(world).empty());
}

TEST(World, TurnsInAQuestToMeetPeopleForItsGold) {
  nanommo::World world(1, nanommo::Terrain(), Town());
  const People people = Settle(world);
  nanommo::Player alice = With(1, true);
  alice.quests[kFaces] = 0b111;
  world.Join(1, alice);
  const uint32_t experience = world.players().at(1).experience;
  const uint64_t gold = world.players().at(1).inventory.items().gold();

  ASSERT_TRUE(world.quests().TurnIn(1, people.storyteller, kFaces).ok());
  EXPECT_EQ(world.players().at(1).experience, experience + 100);
  EXPECT_EQ(world.players().at(1).inventory.items().gold(), gold + 50);
  EXPECT_EQ(QuestLines(world),
            std::vector<std::string>{
                "You've done Faces, for 100 experience and 50 aurei."});
  EXPECT_EQ(world.quests().Take(1, people.storyteller, kFaces).message(),
            "You've done Faces already.");
}

TEST(World, GivesAStartingQuestOnceToNewAndOldPlayers) {
  nanommo::World world(1, nanommo::Terrain(), Town());
  const People people = Settle(world);
  world.Join(1, {});
  nanommo::Player old = With(1, true);
  old.quests_done = {1};
  old.flags = {"bones"};
  world.Join(2, old);
  EXPECT_EQ(world.players().at(1).quests,
            (std::map<uint32_t, uint32_t>{{kFaces, 0}}));
  EXPECT_EQ(world.players().at(2).quests,
            (std::map<uint32_t, uint32_t>{{kFaces, 0}}));
  EXPECT_EQ(world.quests().Take(1, people.storyteller, kFaces).message(),
            "You're on Faces already.");

  ASSERT_TRUE(world.quests().Hear(1, people.storyteller, kFaces).ok());
  const nanommo::Player saved = world.players().at(1);
  world.Leave(1);
  world.Join(1, saved);
  EXPECT_EQ(world.players().at(1).quests.at(kFaces), 0b001u);
}

TEST(World, GivesAStartingQuestBackOnlyWhenAsked) {
  nanommo::World world(1, nanommo::Terrain(), Town());
  const People people = Settle(world);
  world.Join(1, {});
  ASSERT_TRUE(world.quests().GiveUp(1, kFaces).ok());
  const nanommo::Player saved = world.players().at(1);
  world.Leave(1);
  world.Join(1, saved);
  EXPECT_TRUE(world.players().at(1).quests.empty());
  EXPECT_TRUE(world.quests().Take(1, people.storyteller, kFaces).ok());
}

TEST(World, StartsTheQuestsOfAPlayerOver) {
  nanommo::Content content = *Town();
  content.quests.at(kFaces).add_sets("bones");
  nanommo::World world(
      1, nanommo::Terrain(),
      std::make_shared<const nanommo::Content>(std::move(content)));
  world.Join(1, {.quests = {{kFaces, 0b011}},
                 .quests_done = {1},
                 .flags = {"bones", "offered_4", nanommo::WatchedFlag(1)}});
  const uint32_t before = world.players().at(1).quests_revision;

  world.quests().StartOver(1);
  const nanommo::Player& player = world.players().at(1);
  EXPECT_EQ(player.quests, (std::map<uint32_t, uint32_t>{{kFaces, 0}}));
  EXPECT_TRUE(player.quests_done.empty());
  EXPECT_FALSE(player.flags.contains("bones"));
  EXPECT_TRUE(player.flags.contains(nanommo::WatchedFlag(1)));
  EXPECT_GT(player.quests_revision, before);

  world.quests().StartOver(2);
}

TEST(World, RecordsWhatPlayersDoForTheAnalytics) {
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Gear(), {}, Looted(),
                             nanommo::testing::Bones()));
  const uint32_t guard =
      world.Spawn(nanommo::Npc{.name = "Guard", .kind = 1, .x = 3.0f});
  world.Join(1, {.name = "alice", .land = 1});
  ASSERT_TRUE(world.quests().Take(1, guard, 1).ok());
  Kill(world, 1);
  ASSERT_TRUE(world.bags().PickUpAll(1).ok());

  std::vector<nanommo::Event> events = world.TakeEvents();
  std::erase_if(events, [](const nanommo::Event& event) {
    return event.kind == nanommo::Event::Kind::kLevel ||
           !nanommo::ForAnalytics(event.kind);
  });
  ASSERT_EQ(events.size(), 4u);
  EXPECT_EQ(events[0].kind, nanommo::Event::Kind::kTake);
  EXPECT_EQ(events[0].quest, 1u);
  EXPECT_EQ(events[0].player, "alice");
  EXPECT_EQ(events[0].land, 1);
  EXPECT_EQ(events[1].kind, nanommo::Event::Kind::kKill);
  EXPECT_EQ(events[1].monster, 1u);
  EXPECT_EQ(events[2].kind, nanommo::Event::Kind::kLoot);
  EXPECT_EQ(events[2].item, kBone);
  EXPECT_EQ(events[2].count, 2u);
  EXPECT_EQ(events[3].kind, nanommo::Event::Kind::kLoot);
  EXPECT_EQ(events[3].item, kBlade);
  EXPECT_TRUE(world.TakeEvents().empty());
}

TEST(World, RecordsTheBlowsAndTheHealingForThePlayersToSee) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Gear()));
  world.Join(1, {.health = 50});
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f));
  ASSERT_TRUE(world.bags().Use(1, 0).ok());
  world.Pick(1, skeleton);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  RunOneSecond(world);

  const std::vector<nanommo::Event> events = world.TakeEvents();
  const auto first = [&events](nanommo::Event::Kind kind) {
    return std::ranges::find(events, kind, &nanommo::Event::kind);
  };
  const auto heal = first(nanommo::Event::Kind::kHeal);
  ASSERT_NE(heal, events.end());
  EXPECT_EQ(heal->player_id, 1u);
  EXPECT_EQ(heal->amount, 40u);
  const auto hit = first(nanommo::Event::Kind::kHit);
  ASSERT_NE(hit, events.end());
  EXPECT_EQ(hit->player_id, 1u);
  EXPECT_EQ(hit->monster_id, skeleton);
  EXPECT_EQ(hit->amount, 15u);
  const auto hurt = first(nanommo::Event::Kind::kHurt);
  ASSERT_NE(hurt, events.end());
  EXPECT_EQ(hurt->player_id, 1u);
  EXPECT_EQ(hurt->amount, 5u);
}

TEST(World, SaysWhenItMovesAPlayerItself) {
  nanommo::World world;
  world.Join(1, {});

  world.SetInput(1, 1.0f, 0.0f, false);
  world.Step(kTick);
  EXPECT_FALSE(world.players().at(1).steered);

  world.SetInput(1, 0.0f, 0.0f, false);
  world.WalkTo(1, {4.0f, 3.0f});
  world.Step(kTick);
  EXPECT_TRUE(world.players().at(1).steered);
}

TEST(World, AMonsterNobodysNearThinksOnceASecondWithTheTimeItMissed) {
  nanommo::World world;
  world.Join(1, {});
  const uint32_t id = world.Spawn(
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 200.0f, 0.0f));
  const std::chrono::nanoseconds rest = world.monsters().at(id).rest;

  int thought = 0;
  for (int tick = 0; tick < 20; ++tick) {
    const std::chrono::nanoseconds before = world.monsters().at(id).rest;
    world.Step(kTick);
    thought += world.monsters().at(id).rest != before ? 1 : 0;
  }
  EXPECT_EQ(thought, 1);
  EXPECT_EQ(world.monsters().at(id).rest, rest - std::chrono::seconds(1));
}

TEST(World, AMonsterNearAPlayerThinksEveryTick) {
  nanommo::World world;
  world.Join(1, {});
  const uint32_t id = world.Spawn(
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 70.0f, 0.0f));

  for (int tick = 0; tick < 20; ++tick) {
    const std::chrono::nanoseconds before = world.monsters().at(id).rest;
    world.Step(kTick);
    EXPECT_EQ(world.monsters().at(id).rest, before - kTick);
  }
}

TEST(World, AMonsterCatchesUpAsSoonAsAPlayerComesNear) {
  nanommo::World world;
  const uint32_t id = world.Spawn(
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 70.0f, 0.0f));
  const std::chrono::nanoseconds rest = world.monsters().at(id).rest;

  for (int tick = 0; tick < 5; ++tick) {
    world.Step(kTick);
  }
  EXPECT_EQ(world.monsters().at(id).rest, rest);

  world.Join(1, {});
  world.Step(kTick);
  EXPECT_EQ(world.monsters().at(id).rest, rest - 6 * kTick);
}

TEST(World, MonstersNobodysNearTakeTurns) {
  nanommo::World world;
  for (int monster = 0; monster < 40; ++monster) {
    world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 200.0f, 0.0f));
  }
  RunOneSecond(world);
  std::map<uint32_t, std::chrono::nanoseconds> rests;
  for (const auto& [id, monster] : world.monsters()) {
    rests[id] = monster.rest;
  }

  for (int tick = 0; tick < 20; ++tick) {
    world.Step(kTick);
    EXPECT_EQ(world.thinking().monsters, 2);
  }
  for (const auto& [id, monster] : world.monsters()) {
    EXPECT_EQ(monster.rest, rests.at(id) - std::chrono::seconds(1));
  }
}

TEST(World, ABossThinksEveryTickNearOrNot) {
  nanommo::World world;
  nanommo::Monster boss =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 200.0f, 0.0f);
  boss.phases.resize(1);
  const uint32_t id = world.Spawn(boss);

  for (int tick = 0; tick < 20; ++tick) {
    const std::chrono::nanoseconds before = world.monsters().at(id).rest;
    world.Step(kTick);
    EXPECT_EQ(world.monsters().at(id).rest, before - kTick);
  }
}

TEST(World, AMonsterNobodysNearStillComesBack) {
  nanommo::World world(1, nanommo::Terrain(),
                       nanommo::testing::With(nanommo::testing::Sword()));
  world.Join(1, {});
  nanommo::Monster weak =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f);
  weak.max_health = 10;
  const uint32_t id = world.Spawn(weak);
  world.Pick(1, id);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  RunOneSecond(world);
  ASSERT_EQ(world.monsters().at(id).motion, nanommo::Motion::kDead);

  world.Leave(1);
  for (int second = 1; second < nanommo::World::kRespawnTime.count();
       ++second) {
    RunOneSecond(world);
  }
  EXPECT_EQ(world.monsters().at(id).motion, nanommo::Motion::kDead);
  RunOneSecond(world);
  RunOneSecond(world);
  EXPECT_NE(world.monsters().at(id).motion, nanommo::Motion::kDead);
}

TEST(World, AFireWalkedIntoBurnsForAWhileAfter) {
  nanommo::World world;
  world.AddFire({.x = 2.0f});
  world.Join(1, {.name = "alice", .health = 50});
  world.SetInput(1, 1.0f, 0.0f, false);
  for (int tick = 0; tick < 40 && world.players().at(1).burning ==
                                      std::chrono::nanoseconds::zero();
       ++tick) {
    world.Step(kTick);
  }
  world.SetInput(1, 0.0f, 0.0f, false);
  const nanommo::Player& alice = world.players().at(1);
  EXPECT_GT(alice.burning, std::chrono::nanoseconds::zero());
  EXPECT_EQ(alice.health, 50 - nanommo::kFireBurn);
  EXPECT_EQ(nanommo::ToProtocol(1, alice).afflictions(0),
            nanommo::protocol::AFFLICTION_BURNING);
  RunOneSecond(world);
  EXPECT_EQ(alice.health, 50 - 2 * nanommo::kFireBurn);
  world.SetInput(1, 1.0f, 0.0f, false);
  RunOneSecond(world);
  world.SetInput(1, 0.0f, 0.0f, false);
  for (int second = 0; second < 5; ++second) {
    RunOneSecond(world);
  }
  EXPECT_EQ(alice.burning, std::chrono::nanoseconds::zero());
  EXPECT_TRUE(nanommo::ToProtocol(1, alice).afflictions().empty());
  const int left = alice.health;
  EXPECT_LT(left, 50 - 3 * nanommo::kFireBurn);
  RunOneSecond(world);
  EXPECT_EQ(alice.health, left);
}

TEST(World, AFireLeavesTheInvincibleAlone) {
  nanommo::World world;
  world.AddFire({});
  world.Join(1, {.name = "alice", .health = 50, .invincible = true});
  RunOneSecond(world);
  EXPECT_EQ(world.players().at(1).health, 50);
  EXPECT_EQ(world.players().at(1).burning, std::chrono::nanoseconds::zero());
}

TEST(World, RollsANumberUpToTheMostForThePlayersNearby) {
  nanommo::World world;
  world.Join(1, {.name = "alice"});
  for (int roll = 0; roll < 50; ++roll) {
    const absl::StatusOr<nanommo::Sentence> rolled = world.Roll(1, 6);
    ASSERT_TRUE(rolled.ok());
    EXPECT_EQ(rolled->message.text(), "$0 rolls $1 (1 to $2).");
    const uint64_t number = rolled->message.args(1).number();
    EXPECT_GE(number, 1u);
    EXPECT_LE(number, 6u);
    EXPECT_EQ(rolled->message.args(2).number(), 6u);
  }
  EXPECT_FALSE(world.Roll(1, 1).ok());
  EXPECT_FALSE(world.Roll(1, nanommo::World::kMostRolled + 1).ok());
  EXPECT_FALSE(world.Roll(2, 6).ok());
}
