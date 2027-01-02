#include "client/ui/combat_text.h"

#include <algorithm>
#include <cstdint>

#include "gtest/gtest.h"

#include "common/protocol/nanommo.pb.h"

namespace {
nanommo::protocol::Event Happened(nanommo::protocol::EventKind kind,
                                  uint32_t player, uint32_t amount,
                                  uint32_t monster = 0) {
  nanommo::protocol::Event event;
  event.set_kind(kind);
  event.set_player(player);
  event.set_amount(amount);
  event.set_monster(monster);
  return event;
}

}  // namespace

TEST(CombatText, ShowsEachEventOverItsUnitUntilItFades) {
  nanommo::CombatText text;
  text.Add(Happened(nanommo::protocol::EVENT_HIT, 1, 15, 7), 1);
  text.Add(Happened(nanommo::protocol::EVENT_HEAL, 2, 40), 1);
  text.Add(Happened(nanommo::protocol::EVENT_LEVEL, 1, 5), 1);
  ASSERT_EQ(text.popups().size(), 3u);
  const nanommo::Popup& hit = text.popups()[0];
  EXPECT_EQ(hit.text, "15");
  EXPECT_EQ(hit.unit, 7u);
  EXPECT_TRUE(hit.monster);
  const nanommo::Popup& heal = text.popups()[1];
  EXPECT_EQ(heal.text, "+40");
  EXPECT_EQ(heal.unit, 2u);
  EXPECT_FALSE(heal.monster);
  EXPECT_LT(heal.scale, hit.scale);
  EXPECT_EQ(text.popups()[2].text, "Level 5");

  text.Add(Happened(static_cast<nanommo::protocol::EventKind>(9), 1, 3), 1);
  EXPECT_EQ(text.popups().size(), 3u);

  text.Update(nanommo::CombatText::kLife / 2);
  EXPECT_EQ(text.popups().size(), 3u);
  text.Update(nanommo::CombatText::kLife / 2);
  EXPECT_TRUE(text.popups().empty());
}

TEST(CombatText, WeighsAHitAgainstYourUsualOnes) {
  nanommo::CombatText text;
  for (int i = 0; i < 6; ++i) {
    text.Add(Happened(nanommo::protocol::EVENT_HIT, 1, 20, 7), 1);
  }
  text.Add(Happened(nanommo::protocol::EVENT_HIT, 2, 400, 7), 1);
  text.Add(Happened(nanommo::protocol::EVENT_HIT, 1, 34, 7), 1);
  text.Add(Happened(nanommo::protocol::EVENT_HIT, 1, 90, 7), 1);
  text.Add(Happened(nanommo::protocol::EVENT_HIT, 1, 8, 7), 1);
  ASSERT_EQ(text.popups().size(), 10u);
  EXPECT_EQ(text.popups()[0].heavy, 0.0f);
  EXPECT_EQ(text.popups()[5].heavy, 0.0f);
  EXPECT_EQ(text.popups()[6].heavy, 0.0f);
  EXPECT_NEAR(text.popups()[7].heavy, 0.55f, 0.01f);
  EXPECT_EQ(text.popups()[8].heavy, 1.0f);
  EXPECT_EQ(text.popups()[9].heavy, 0.0f);
}

TEST(CombatText, LandsLargeSettlesAndThenRises) {
  nanommo::Popup hurt{.text = "-20"};
  EXPECT_NEAR(nanommo::PoseOf(hurt).scale, 1.25f, 0.001f);
  hurt.age = 0.18f;
  EXPECT_NEAR(nanommo::PoseOf(hurt).scale, 1.0f, 0.01f);
  EXPECT_EQ(nanommo::PoseOf(hurt).rise, 0.0f);
  EXPECT_EQ(nanommo::PoseOf(hurt).shown, 1.0f);
  hurt.age = 0.99f * nanommo::CombatText::kLife;
  EXPECT_GT(nanommo::PoseOf(hurt).rise, 0.9f);
  EXPECT_LT(nanommo::PoseOf(hurt).shown, 0.1f);
}

TEST(CombatText, TellsYourHitsOnMonstersAndPlayersFromTheRest) {
  nanommo::CombatText text;
  text.Add(Happened(nanommo::protocol::EVENT_HIT, 1, 15, 7), 1);
  text.Add(Happened(nanommo::protocol::EVENT_HIT, 2, 15, 7), 1);
  text.Add(Happened(nanommo::protocol::EVENT_HURT, 1, 15), 1);
  nanommo::protocol::Event rival =
      Happened(nanommo::protocol::EVENT_HURT, 7, 20);
  rival.set_striker(1);
  text.Add(rival, 1);
  rival.set_striker(2);
  text.Add(rival, 1);
  ASSERT_EQ(text.popups().size(), 5u);
  EXPECT_TRUE(text.popups()[0].hit);
  EXPECT_FALSE(text.popups()[1].hit);
  EXPECT_FALSE(text.popups()[2].hit);
  EXPECT_TRUE(text.popups()[3].hit);
  EXPECT_EQ(text.popups()[3].text, "20");
  EXPECT_EQ(text.popups()[3].unit, 7u);
  EXPECT_FALSE(text.popups()[3].monster);
  EXPECT_FALSE(text.popups()[4].hit);
  EXPECT_EQ(text.popups()[4].text, "-20");
}

TEST(CombatText, LandsYourHitAndLetsItRiseUntilItIsGone) {
  nanommo::Popup hit{.text = "20", .monster = true, .hit = true};
  EXPECT_NEAR(nanommo::PoseOf(hit).scale, 1.5f, 0.001f);
  EXPECT_EQ(nanommo::PoseOf(hit).rise, 0.0f);
  hit.age = 0.13f;
  EXPECT_NEAR(nanommo::PoseOf(hit).scale, 1.0f, 0.001f);
  float rise = nanommo::PoseOf(hit).rise;
  for (; hit.age < 0.75f; hit.age += 0.1f) {
    EXPECT_GE(nanommo::PoseOf(hit).rise, rise);
    EXPECT_EQ(nanommo::PoseOf(hit).shown, 1.0f);
    rise = nanommo::PoseOf(hit).rise;
  }
  hit.age = nanommo::CombatText::kYours;
  EXPECT_NEAR(nanommo::PoseOf(hit).rise, 1.0f, 0.001f);
  EXPECT_EQ(nanommo::PoseOf(hit).shown, 0.0f);
  EXPECT_LT(hit.age, nanommo::CombatText::kLife);
}

TEST(CombatText, TellsYourCriticalHitsFromTheOthers) {
  nanommo::CombatText text;
  nanommo::protocol::Event critical =
      Happened(nanommo::protocol::EVENT_HIT, 1, 60, 7);
  critical.set_result(nanommo::protocol::HIT_CRITICAL);
  text.Add(Happened(nanommo::protocol::EVENT_HIT, 1, 20, 7), 1);
  text.Add(critical, 1);
  text.Add(Happened(nanommo::protocol::EVENT_HIT, 1, 20, 7), 1);
  critical.set_player(2);
  text.Add(critical, 1);
  ASSERT_EQ(text.popups().size(), 4u);
  EXPECT_EQ(text.popups()[0].result, nanommo::protocol::HIT_NORMAL);
  EXPECT_EQ(text.popups()[1].result, nanommo::protocol::HIT_CRITICAL);
  EXPECT_TRUE(text.popups()[1].hit);
  EXPECT_EQ(text.popups()[2].heavy, 0.0f);
  EXPECT_EQ(text.popups()[3].result, nanommo::protocol::HIT_CRITICAL);
  EXPECT_FALSE(text.popups()[3].hit);
}

TEST(CombatText, LeavesTheNumbersOfAFarFightOut) {
  EXPECT_EQ(nanommo::FromAfar(8.0f).scale, 1.0f);
  EXPECT_EQ(nanommo::FromAfar(8.0f).shown, 1.0f);
  EXPECT_LT(nanommo::FromAfar(15.0f).scale, 0.9f);
  EXPECT_LT(nanommo::FromAfar(15.0f).shown, 0.8f);
  EXPECT_GT(nanommo::FromAfar(15.0f).shown, 0.5f);
  EXPECT_EQ(nanommo::FromAfar(30.0f).shown, 0.0f);
}

TEST(CombatText, WritesTheWoundsOfSeveralAttackersBesideEachOther) {
  nanommo::CombatText text;
  for (int attacker = 0; attacker < 3; ++attacker) {
    text.Add(Happened(nanommo::protocol::EVENT_HURT, 1, 4), 1);
    text.Update(0.1f);
  }
  ASSERT_EQ(text.popups().size(), 3u);
  EXPECT_EQ(text.popups()[0].turn, 0u);
  EXPECT_EQ(text.popups()[1].turn, 1u);
  EXPECT_EQ(text.popups()[2].turn, 2u);
  text.Add(Happened(nanommo::protocol::EVENT_HEAL, 1, 40), 1);
  EXPECT_EQ(text.popups()[3].turn, 0u);
}

TEST(CombatText, KeepsTheWoundsOfOneAttackerInTheMiddle) {
  nanommo::CombatText text;
  text.Add(Happened(nanommo::protocol::EVENT_HURT, 1, 4), 1);
  text.Update(0.9f);
  text.Add(Happened(nanommo::protocol::EVENT_HURT, 1, 4), 1);
  ASSERT_EQ(text.popups().size(), 2u);
  EXPECT_EQ(text.popups()[1].turn, 0u);
}

TEST(CombatText, WritesTwoHitsOnAnotherPlayerBesideEachOther) {
  nanommo::CombatText text;
  text.Add(Happened(nanommo::protocol::EVENT_HURT, 2, 40), 1);
  text.Add(Happened(nanommo::protocol::EVENT_HURT, 3, 50), 1);
  text.Add(Happened(nanommo::protocol::EVENT_HURT, 2, 60), 1);
  ASSERT_EQ(text.popups().size(), 3u);
  EXPECT_EQ(text.popups()[0].turn, 0u);
  EXPECT_EQ(text.popups()[1].turn, 0u);
  EXPECT_EQ(text.popups()[2].turn, 1u);
}

TEST(CombatText, WritesAWordForAMiss) {
  nanommo::CombatText text;
  nanommo::protocol::Event missed =
      Happened(nanommo::protocol::EVENT_HIT, 1, 0, 7);
  missed.set_result(nanommo::protocol::HIT_MISSED);
  text.Add(Happened(nanommo::protocol::EVENT_HIT, 1, 20, 7), 1);
  text.Add(missed, 1);
  text.Add(Happened(nanommo::protocol::EVENT_HIT, 1, 20, 7), 1);
  missed.set_kind(nanommo::protocol::EVENT_HURT);
  text.Add(missed, 1);
  ASSERT_EQ(text.popups().size(), 4u);
  EXPECT_EQ(text.popups()[1].text, "Miss");
  EXPECT_TRUE(text.popups()[1].hit);
  EXPECT_EQ(text.popups()[2].heavy, 0.0f);
  EXPECT_EQ(text.popups()[3].text, "Miss");
  EXPECT_FALSE(text.popups()[3].monster);
}

TEST(CombatText, PopsACriticalHitBeforeItRises) {
  nanommo::Popup hit{
      .text = "30", .hit = true, .result = nanommo::protocol::HIT_CRITICAL};
  EXPECT_NEAR(nanommo::PoseOf(hit).scale, 1.8f, 0.001f);
  float least = 1.8f;
  for (; hit.age < nanommo::CombatText::kPops; hit.age += 0.01f) {
    EXPECT_EQ(nanommo::PoseOf(hit).rise, 0.0f);
    least = std::min(least, nanommo::PoseOf(hit).scale);
  }
  EXPECT_LT(least, 0.95f);
  hit.age = nanommo::CombatText::kPops;
  EXPECT_NEAR(nanommo::PoseOf(hit).scale, 1.0f, 0.001f);
  hit.age = 0.5f;
  EXPECT_GT(nanommo::PoseOf(hit).rise, 0.0f);
  EXPECT_EQ(nanommo::PoseOf(hit).shown, 1.0f);
  hit.age = nanommo::CombatText::kYours + nanommo::CombatText::kPops;
  EXPECT_EQ(nanommo::PoseOf(hit).shown, 0.0f);
  EXPECT_LT(hit.age, nanommo::CombatText::kLife);
}

TEST(CombatText, LetsAHitLeaveWhenANewOneTakesItsPlace) {
  nanommo::CombatText text;
  text.Add(Happened(nanommo::protocol::EVENT_HIT, 1, 15, 7), 1);
  text.Add(Happened(nanommo::protocol::EVENT_HIT, 1, 15, 7), 1);
  text.Add(Happened(nanommo::protocol::EVENT_HIT, 1, 15, 7), 1);
  EXPECT_EQ(nanommo::PoseOf(text.popups()[0]).shown, 1.0f);
  text.Add(Happened(nanommo::protocol::EVENT_HIT, 1, 15, 7), 1);
  ASSERT_EQ(text.popups().size(), 4u);
  EXPECT_LT(nanommo::PoseOf(text.popups()[0]).shown, 0.4f);
  EXPECT_EQ(nanommo::PoseOf(text.popups()[1]).shown, 1.0f);
  EXPECT_EQ(nanommo::PoseOf(text.popups()[2]).shown, 1.0f);
  EXPECT_EQ(nanommo::PoseOf(text.popups()[3]).shown, 1.0f);
  text.Update(0.1f);
  EXPECT_LT(nanommo::PoseOf(text.popups()[0]).shown, 0.01f);
}
