#include "server/world/rolls.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/skills.h"
#include "common/terrain/terrain.h"
#include "server/testing/test_content.h"
#include "server/world/duels.h"
#include "server/world/monsters.h"
#include "server/world/world.h"

namespace {

constexpr std::chrono::milliseconds kTick(50);

nanommo::combat::Combat Rules(uint32_t chance, uint32_t most) {
  nanommo::combat::Combat rules;
  rules.mutable_critical()->set_chance(chance);
  rules.mutable_critical()->set_most(most);
  rules.mutable_critical()->set_damage(1.5f);
  return rules;
}

int CriticalOf(const nanommo::combat::Combat& rules, int added, int blows) {
  std::mt19937 random(7);
  int critical = 0;
  for (int i = 0; i < blows; ++i) {
    const nanommo::RolledBlow blow =
        nanommo::RollBlow(rules, {.critical = added}, 0, 15, random);
    const bool harder = blow.result == nanommo::protocol::HIT_CRITICAL;
    EXPECT_EQ(blow.damage, harder ? 23 : 15);
    critical += harder ? 1 : 0;
  }
  return critical;
}

nanommo::combat::Combat Missing() {
  nanommo::combat::Combat rules;
  rules.mutable_miss()->set_chance(100);
  rules.mutable_miss()->set_most(100);
  return rules;
}

std::shared_ptr<const nanommo::Content> Always(
    const nanommo::combat::Combat& rules = Rules(100, 100)) {
  nanommo::Content content = *nanommo::testing::With(nanommo::testing::Sword(),
                                                     *nanommo::ParseSkills(R"pb(
                                                       skills {
                                                         id: 1
                                                         name: "Kindle"
                                                         level: 1
                                                         effect {
                                                           cast_ms: 1000
                                                           hit_ms: 500
                                                           reach: 2.5
                                                           damage: 10
                                                           burn: 4
                                                           burn_ms: 3000
                                                         }
                                                       }
                                                     )pb"));
  content.combat = rules;
  return std::make_shared<const nanommo::Content>(std::move(content));
}

std::vector<nanommo::Event> Hits(nanommo::World& world,
                                 nanommo::Event::Kind kind,
                                 std::chrono::milliseconds time) {
  std::vector<nanommo::Event> hits;
  for (std::chrono::milliseconds run{0}; run < time; run += kTick) {
    world.Step(kTick);
    for (nanommo::Event& event : world.TakeEvents()) {
      if (event.kind == kind) {
        hits.push_back(std::move(event));
      }
    }
  }
  return hits;
}

}  // namespace

TEST(Rolls, LandsCriticalHitsAsOftenAsTheChanceSays) {
  constexpr int kBlows = 20000;
  EXPECT_NEAR(CriticalOf(Rules(5, 30), 0, kBlows), 0.05 * kBlows, 150);
  EXPECT_NEAR(CriticalOf(Rules(5, 30), 10, kBlows), 0.15 * kBlows, 250);
  EXPECT_NEAR(CriticalOf(Rules(5, 30), 95, kBlows), 0.3 * kBlows, 300);
}

TEST(Rolls, LeavesTheRandomNumbersAloneWithoutAChance) {
  std::mt19937 random(7);
  const std::mt19937 before = random;
  const nanommo::RolledBlow blow =
      nanommo::RollBlow({}, {.critical = 50}, 50, 15, random);
  EXPECT_EQ(blow.damage, 15);
  EXPECT_EQ(blow.result, nanommo::protocol::HIT_NORMAL);
  EXPECT_FALSE(nanommo::RollMiss({}, 0, 50, random));
  EXPECT_EQ(random, before);
}

TEST(Rolls, TellsWhatABlowWasRolledWith) {
  std::mt19937 random(7);
  const nanommo::RolledBlow blow = nanommo::RollBlow(
      Missing(), {.critical = 5, .accuracy = 3}, 10, 15, random);
  EXPECT_EQ(blow.result, nanommo::protocol::HIT_MISSED);
  ASSERT_TRUE(blow.roll.has_value());
  EXPECT_EQ(blow.roll->accuracy(), 3);
  EXPECT_EQ(blow.roll->critical(), 5);
  EXPECT_EQ(blow.roll->dodge(), 10);
  EXPECT_EQ(blow.roll->damage(), 15u);

  const nanommo::RolledBlow at_tower =
      nanommo::RollBlow(Missing(), {}, std::nullopt, 15, random);
  ASSERT_TRUE(at_tower.roll.has_value());
  EXPECT_FALSE(at_tower.roll->has_dodge());
}

TEST(Rolls, HitsAMonsterHarderAndBurnsItAsBefore) {
  nanommo::World world(1, nanommo::Terrain(), Always());
  world.Join(1, {.skills = {1}});
  nanommo::monsters::Kind kind = nanommo::testing::Skeleton();
  kind.set_max_health(500);
  const uint32_t skeleton = world.Spawn(nanommo::MonsterOf(kind, 1.0f, 0.0f));
  world.Pick(1, skeleton);
  world.UseSkill(1, 1);
  const std::vector<nanommo::Event> hits =
      Hits(world, nanommo::Event::Kind::kHit, std::chrono::milliseconds(2500));
  ASSERT_GE(hits.size(), 3u);
  EXPECT_EQ(hits[0].amount, 15u);
  EXPECT_EQ(hits[0].result, nanommo::protocol::HIT_CRITICAL);
  EXPECT_EQ(hits[1].amount, 4u);
  EXPECT_EQ(hits[1].result, nanommo::protocol::HIT_NORMAL);
}

TEST(Rolls, HitsADuelistHarder) {
  nanommo::World world(1, nanommo::Terrain(), Always());
  world.Join(1, {.name = "alice"});
  world.Join(2, {.name = "bob", .x = 1.0f});
  ASSERT_TRUE(world.dueling().Ask(1, "bob").ok());
  ASSERT_TRUE(world.dueling().Answer(2, true).ok());
  Hits(world, nanommo::Event::Kind::kHurt, nanommo::Duels::kCountdown);
  world.Pick(1, 0, 2);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  const std::vector<nanommo::Event> hurt =
      Hits(world, nanommo::Event::Kind::kHurt, std::chrono::seconds(1));
  ASSERT_EQ(hurt.size(), 1u);
  EXPECT_EQ(hurt[0].player_id, 2u);
  EXPECT_EQ(hurt[0].amount, 23u);
  EXPECT_EQ(hurt[0].result, nanommo::protocol::HIT_CRITICAL);
  EXPECT_EQ(world.players().at(2).health, 100 - 23);
}

TEST(Rolls, MissesAsOftenAsAccuracyAndDodgeSay) {
  constexpr int kBlows = 20000;
  nanommo::combat::Combat rules = Rules(5, 30);
  rules.mutable_miss()->set_chance(5);
  rules.mutable_miss()->set_most(40);
  const auto share = [&](int accuracy, std::optional<int> dodge) {
    std::mt19937 random(7);
    int missed = 0;
    int critical = 0;
    for (int i = 0; i < kBlows; ++i) {
      const nanommo::RolledBlow blow =
          nanommo::RollBlow(rules, {.accuracy = accuracy}, dodge, 15, random);
      missed += blow.result == nanommo::protocol::HIT_MISSED ? 1 : 0;
      critical += blow.result == nanommo::protocol::HIT_CRITICAL ? 1 : 0;
      EXPECT_EQ(blow.damage == 0, blow.result == nanommo::protocol::HIT_MISSED);
    }
    EXPECT_NEAR(critical, 0.05 * kBlows, 150);
    return static_cast<double>(missed) / kBlows;
  };
  EXPECT_NEAR(share(0, 0), 0.05, 0.01);
  EXPECT_NEAR(share(3, 10), 0.12, 0.01);
  EXPECT_NEAR(share(0, 1000), 0.4, 0.01);
  EXPECT_EQ(share(5, 0), 0.0);
  EXPECT_EQ(share(0, std::nullopt), 0.0);
}

TEST(Rolls, AMissDoesNothingToAMonsterButProvokeIt) {
  nanommo::World world(1, nanommo::Terrain(), Always(Missing()));
  world.Join(1, {.skills = {1}});
  nanommo::monsters::Kind kind = nanommo::testing::Skeleton();
  kind.mutable_fight()->set_sight(0.0f);
  const uint32_t skeleton = world.Spawn(nanommo::MonsterOf(kind, 1.0f, 0.0f));
  world.Pick(1, skeleton);
  world.UseSkill(1, 1);
  const std::vector<nanommo::Event> hits =
      Hits(world, nanommo::Event::Kind::kHit, std::chrono::milliseconds(600));
  ASSERT_EQ(hits.size(), 1u);
  EXPECT_EQ(hits[0].result, nanommo::protocol::HIT_MISSED);
  EXPECT_EQ(hits[0].amount, 0u);
  const nanommo::Monster& monster = world.monsters().at(skeleton);
  EXPECT_EQ(monster.health, 50);
  EXPECT_EQ(monster.burning, std::chrono::nanoseconds::zero());
  EXPECT_EQ(monster.chilled, std::chrono::nanoseconds::zero());
  EXPECT_FLOAT_EQ(monster.push_x, 0.0f);
  EXPECT_EQ(monster.prey, 1u);
}

TEST(Rolls, AMonsterMissesAPlayerWithoutAnInterruption) {
  nanommo::World world(1, nanommo::Terrain(), Always(Missing()));
  world.Join(1, {});
  world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 1.0f, 0.0f));
  const std::vector<nanommo::Event> hurt =
      Hits(world, nanommo::Event::Kind::kHurt, std::chrono::seconds(3));
  ASSERT_FALSE(hurt.empty());
  for (const nanommo::Event& event : hurt) {
    EXPECT_EQ(event.result, nanommo::protocol::HIT_MISSED);
    EXPECT_EQ(event.amount, 0u);
  }
  EXPECT_EQ(world.players().at(1).health,
            nanommo::MaxHealthOf(world.players().at(1)));
}

TEST(Rolls, ADuelistMissesAnother) {
  nanommo::World world(1, nanommo::Terrain(), Always(Missing()));
  world.Join(1, {.name = "alice"});
  world.Join(2, {.name = "bob", .x = 1.0f});
  ASSERT_TRUE(world.dueling().Ask(1, "bob").ok());
  ASSERT_TRUE(world.dueling().Answer(2, true).ok());
  Hits(world, nanommo::Event::Kind::kHurt, nanommo::Duels::kCountdown);
  world.Pick(1, 0, 2);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  const std::vector<nanommo::Event> hurt =
      Hits(world, nanommo::Event::Kind::kHurt, std::chrono::seconds(1));
  ASSERT_EQ(hurt.size(), 1u);
  EXPECT_EQ(hurt[0].striker, 1u);
  EXPECT_EQ(hurt[0].result, nanommo::protocol::HIT_MISSED);
  EXPECT_EQ(world.players().at(2).health, 100);
}
