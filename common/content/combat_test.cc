#include "common/content/combat.h"

#include <chrono>
#include <string>

#include "absl/status/status.h"
#include "gtest/gtest.h"

namespace {

nanommo::combat::Critical Rules() {
  nanommo::combat::Critical rules;
  rules.set_chance(5);
  rules.set_most(30);
  rules.set_damage(1.5f);
  return rules;
}

}  // namespace

TEST(Combat, ReadsTheCriticalHits) {
  const absl::StatusOr<nanommo::combat::Combat> rules =
      nanommo::ParseCombat("critical { chance: 5 most: 30 damage: 1.5 }");
  ASSERT_TRUE(rules.ok()) << rules.status();
  EXPECT_EQ(rules->critical().chance(), 5u);
  EXPECT_EQ(rules->critical().most(), 30u);
  EXPECT_FLOAT_EQ(rules->critical().damage(), 1.5f);
}

TEST(Combat, RefusesMissesOutOfOrder) {
  const std::string critical = "critical { chance: 5 most: 30 damage: 1.5 } ";
  EXPECT_TRUE(
      nanommo::ParseCombat(critical + "miss { chance: 5 least: 1 most: 70 }")
          .ok());
  for (const std::string wrong :
       {"miss { chance: 5 least: 6 most: 40 }", "miss { chance: 5 most: 4 }",
        "miss { chance: 5 most: 71 }"}) {
    EXPECT_TRUE(absl::IsInvalidArgument(
        nanommo::ParseCombat(critical + wrong).status()))
        << wrong;
  }
}

TEST(Combat, RefusesChancesOutOfOrderAndWeakCriticalHits) {
  for (const std::string wrong :
       {"critical { chance: 40 most: 30 damage: 1.5 }",
        "critical { chance: 5 most: 101 damage: 1.5 }",
        "critical { chance: 5 most: 30 damage: 0.5 }",
        "critical { chance: 5 most: 30 }", ""}) {
    EXPECT_TRUE(absl::IsInvalidArgument(nanommo::ParseCombat(wrong).status()))
        << wrong;
  }
}

TEST(Combat, AddsItemsToTheChanceUpToTheHighest) {
  EXPECT_FLOAT_EQ(nanommo::CriticalChance(Rules(), 0), 0.05f);
  EXPECT_FLOAT_EQ(nanommo::CriticalChance(Rules(), 10), 0.15f);
  EXPECT_FLOAT_EQ(nanommo::CriticalChance(Rules(), 25), 0.3f);
  EXPECT_FLOAT_EQ(nanommo::CriticalChance(Rules(), 1000), 0.3f);
  EXPECT_FLOAT_EQ(nanommo::CriticalChance(Rules(), -10), 0.0f);
  EXPECT_FLOAT_EQ(nanommo::CriticalChance({}, 1000), 0.0f);
}

TEST(Combat, KeepsTheChanceOfAMissWithinItsLimits) {
  nanommo::combat::Miss rules;
  rules.set_chance(5);
  rules.set_least(1);
  rules.set_most(40);
  EXPECT_FLOAT_EQ(nanommo::MissChance(rules, 0, 0), 0.05f);
  EXPECT_FLOAT_EQ(nanommo::MissChance(rules, 3, 10), 0.12f);
  EXPECT_FLOAT_EQ(nanommo::MissChance(rules, 1000, 0), 0.01f);
  EXPECT_FLOAT_EQ(nanommo::MissChance(rules, 0, 1000), 0.4f);
  EXPECT_FLOAT_EQ(nanommo::MissChance({}, 0, 1000), 0.0f);
}

TEST(Combat, RoundsTheDamageOfACriticalHit) {
  EXPECT_EQ(nanommo::CriticalDamage(Rules(), 15), 23);
  EXPECT_EQ(nanommo::CriticalDamage(Rules(), 20), 30);
  EXPECT_EQ(nanommo::CriticalDamage(Rules(), 0), 0);
}

TEST(Combat, RecoversAShareOfTheHealthOnceASecond) {
  using std::chrono::milliseconds;
  using std::chrono::seconds;
  nanommo::combat::Recovery rules;
  EXPECT_EQ(nanommo::Recovered(rules, 100, seconds(0), seconds(500)), 0);
  rules.set_after_s(10);
  rules.set_full_s(90);
  EXPECT_EQ(nanommo::Recovered(rules, 100, seconds(0), seconds(10)), 0);
  EXPECT_EQ(
      nanommo::Recovered(rules, 100, milliseconds(10950), milliseconds(10999)),
      0);
  EXPECT_EQ(nanommo::Recovered(rules, 100, milliseconds(10950), seconds(11)),
            1);
  int healed = 0;
  for (milliseconds calm{0}; calm < seconds(100); calm += milliseconds(50)) {
    healed += nanommo::Recovered(rules, 1234, calm, calm + milliseconds(50));
  }
  EXPECT_EQ(healed, 1234);
}
