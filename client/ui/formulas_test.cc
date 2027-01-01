#include "client/ui/formulas.h"

#include "gtest/gtest.h"

namespace {

nanommo::combat::Combat Rules() {
  nanommo::combat::Combat rules;
  rules.mutable_critical()->set_chance(5);
  rules.mutable_critical()->set_most(30);
  rules.mutable_critical()->set_damage(1.5f);
  rules.mutable_miss()->set_chance(5);
  rules.mutable_miss()->set_most(40);
  return rules;
}

nanommo::protocol::Event Blow(int accuracy, int critical, int dodge) {
  nanommo::protocol::Event blow;
  blow.set_kind(nanommo::protocol::EVENT_HIT);
  blow.set_amount(16);
  blow.mutable_roll()->set_accuracy(accuracy);
  blow.mutable_roll()->set_critical(critical);
  blow.mutable_roll()->set_dodge(dodge);
  blow.mutable_roll()->set_damage(16);
  return blow;
}

}  // namespace

TEST(Formulas, FillInTheChancesAndTheAverageOfABlow) {
  const nanommo::WorkedBlow worked = nanommo::WorkOut(Rules(), Blow(5, 5, 10));
  EXPECT_EQ(worked.miss, "5% + 10% dodge - 5% accuracy = 10%");
  EXPECT_EQ(worked.critical, "5% + 5% from items = 10%");
  EXPECT_EQ(worked.damage, "16 x 1 = 16, a hit");
  EXPECT_EQ(worked.average, "16 x (1 - 0.10 + 0.5 x 0.10) = 15.2");
}

TEST(Formulas, NameTheLimitThatCutsAChance) {
  EXPECT_EQ(nanommo::WorkOut(Rules(), Blow(0, 0, 50)).miss,
            "5% + 50% dodge + 0% accuracy = 55%, at most 40%");
  EXPECT_EQ(nanommo::WorkOut(Rules(), Blow(3, 0, -5)).miss,
            "5% - 5% dodge - 3% accuracy = -3%, at least 0%");
  EXPECT_EQ(nanommo::WorkOut(Rules(), Blow(0, 40, 0)).critical,
            "5% + 40% from items = 45%, at most 30%");
}

TEST(Formulas, TellAMissACriticalHitAndATower) {
  nanommo::protocol::Event blow = Blow(0, 0, 0);
  blow.mutable_roll()->set_damage(15);
  blow.set_result(nanommo::protocol::HIT_CRITICAL);
  blow.set_amount(23);
  EXPECT_EQ(nanommo::WorkOut(Rules(), blow).damage,
            "round(15 x 1.5) = 23, a critical hit");
  blow.set_result(nanommo::protocol::HIT_MISSED);
  blow.mutable_roll()->clear_dodge();
  const nanommo::WorkedBlow worked = nanommo::WorkOut(Rules(), blow);
  EXPECT_EQ(worked.damage, "15 x 0 = 0, a miss");
  EXPECT_EQ(worked.miss, "0%, all blows hit a tower");
  EXPECT_EQ(worked.average, "15 x (1 - 0.00 + 0.5 x 0.05) = 15.375");
}

TEST(Formulas, KeepTheDelayBetweenItsLimits) {
  EXPECT_EQ(nanommo::WorkOutDelay(0.052), "max(52 + 4, 60) = 60 ms");
  EXPECT_EQ(nanommo::WorkOutDelay(0.0804), "80 + 4 = 84 ms");
  EXPECT_EQ(nanommo::WorkOutDelay(0.2), "min(200 + 4, 150) = 150 ms");
}
