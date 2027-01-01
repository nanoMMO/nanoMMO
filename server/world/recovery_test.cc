#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/terrain/terrain.h"
#include "server/testing/test_content.h"
#include "server/world/duels.h"
#include "server/world/monsters.h"
#include "server/world/world.h"

namespace {

constexpr std::chrono::milliseconds kTick(50);

/// Two points of health a second of a player with 100, after two seconds.
std::shared_ptr<const nanommo::Content> Rules() {
  nanommo::Content content = *nanommo::testing::With(nanommo::testing::Sword());
  content.combat.mutable_recovery()->set_after_s(2);
  content.combat.mutable_recovery()->set_full_s(50);
  return std::make_shared<const nanommo::Content>(std::move(content));
}

void StepFor(nanommo::World& world, std::chrono::milliseconds time) {
  for (std::chrono::milliseconds run{0}; run < time; run += kTick) {
    world.Step(kTick);
  }
}

int HealthOf(const nanommo::World& world, uint32_t player) {
  return world.players().at(player).health;
}

}  // namespace

TEST(Recovery, HealsAPlayerOutsideOfAFightUpToFullHealth) {
  nanommo::World world(1, nanommo::Terrain(), Rules());
  world.Join(1, {.health = 50});
  StepFor(world, std::chrono::milliseconds(2950));
  EXPECT_EQ(HealthOf(world, 1), 50);
  StepFor(world, kTick);
  EXPECT_EQ(HealthOf(world, 1), 52);
  StepFor(world, std::chrono::seconds(60));
  EXPECT_EQ(HealthOf(world, 1), 100);
  for (const nanommo::Event& event : world.TakeEvents()) {
    EXPECT_NE(event.kind, nanommo::Event::Kind::kHeal);
  }
}

TEST(Recovery, StartsAgainAfterABlow) {
  nanommo::World world(1, nanommo::Terrain(), Rules());
  world.Join(1, {.health = 50});
  nanommo::monsters::Kind kind = nanommo::testing::Skeleton();
  kind.set_max_health(1);
  const uint32_t skeleton = world.Spawn(nanommo::MonsterOf(kind, 1.0f, 0.0f));
  world.Pick(1, skeleton);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  std::optional<std::chrono::milliseconds> struck;
  for (std::chrono::milliseconds run{0};
       !struck && run < std::chrono::seconds(3); run += kTick) {
    world.Step(kTick);
    for (const nanommo::Event& event : world.TakeEvents()) {
      if (event.kind == nanommo::Event::Kind::kHit) {
        struck = run;
      }
    }
  }
  ASSERT_TRUE(struck.has_value());
  world.SetInput(1, 0.0f, 0.0f, false, false);
  const int health = HealthOf(world, 1);
  StepFor(world, std::chrono::milliseconds(2950));
  EXPECT_EQ(HealthOf(world, 1), health);
  StepFor(world, std::chrono::milliseconds(100));
  EXPECT_EQ(HealthOf(world, 1), health + 2);
}

TEST(Recovery, WaitsWhileAMonsterHunts) {
  nanommo::World world(1, nanommo::Terrain(), Rules());
  world.Join(1, {.health = 50, .invincible = true});
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f));
  StepFor(world, std::chrono::seconds(10));
  ASSERT_EQ(world.monsters().at(skeleton).prey, 1u);
  EXPECT_EQ(HealthOf(world, 1), 50);
}

TEST(Recovery, WaitsUntilADuelIsOver) {
  nanommo::World world(1, nanommo::Terrain(), Rules());
  world.Join(1, {.name = "alice", .health = 50});
  world.Join(2, {.name = "bob", .x = 1.0f});
  ASSERT_TRUE(world.dueling().Ask(1, "bob").ok());
  ASSERT_TRUE(world.dueling().Answer(2, true).ok());
  StepFor(world, nanommo::Duels::kCountdown + kTick);
  ASSERT_EQ(world.dueling().Opponent(1), 2u);
  const int health = HealthOf(world, 1);
  StepFor(world, std::chrono::seconds(10));
  EXPECT_EQ(HealthOf(world, 1), health);
  world.Leave(2);
  StepFor(world, std::chrono::seconds(4));
  EXPECT_GT(HealthOf(world, 1), health);
}
