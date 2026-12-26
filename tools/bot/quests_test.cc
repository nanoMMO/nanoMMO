#include "tools/bot/quests.h"

#include <cstdint>
#include <optional>

#include "gtest/gtest.h"

#include "common/content/content.h"

namespace {
using nanommo::Errand;

constexpr uint32_t kWebs = 1;
constexpr uint32_t kGuard = 1;
constexpr uint32_t kSpider = 8;
constexpr uint32_t kBroodMother = 9;
constexpr uint32_t kWildcat = 10;

nanommo::Content Content() { return *nanommo::ReadContent(NANOMMO_CONTENT); }

nanommo::protocol::World Seen() {
  nanommo::protocol::World seen;
  nanommo::protocol::Npc* guard = seen.add_npcs();
  guard->set_id(7);
  guard->set_kind(kGuard);
  guard->set_drawn_x(10.0f);
  const auto monster = [&](uint32_t id, uint32_t kind, float x) {
    nanommo::protocol::Monster* added = seen.add_monsters();
    added->set_id(id);
    added->set_kind(kind);
    added->set_drawn_x(x);
  };
  monster(1, kSpider, 20.0f);
  monster(2, kWildcat, 2.0f);
  monster(3, kSpider, -8.0f);
  return seen;
}

}  // namespace

TEST(Quests, TakesAQuestFromItsGiver) {
  const std::optional<Errand> errand =
      nanommo::NextErrand(Content(), {}, Seen(), 0.0f, 0.0f);
  ASSERT_TRUE(errand);
  EXPECT_EQ(errand->kind, Errand::Kind::kTake);
  EXPECT_EQ(errand->quest.npc(), 7u);
  EXPECT_EQ(errand->quest.quest(), kWebs);
  EXPECT_FLOAT_EQ(errand->x, 10.0f);
}

TEST(Quests, GoesForABossNearItFirst) {
  nanommo::protocol::Quests quests;
  (*quests.mutable_on())[kWebs] = 1;
  nanommo::protocol::World seen = Seen();
  nanommo::protocol::Monster* mother = seen.add_monsters();
  mother->set_id(9);
  mother->set_kind(kBroodMother);
  mother->set_phase(1);
  mother->set_drawn_z(-50.0f);

  std::optional<Errand> errand =
      nanommo::NextErrand(Content(), quests, seen, 0.0f, 0.0f);
  ASSERT_TRUE(errand);
  EXPECT_EQ(errand->kind, Errand::Kind::kHunt);
  EXPECT_EQ(errand->monster, 9u);
  EXPECT_FLOAT_EQ(errand->z, -50.0f);

  mother->set_motion(nanommo::protocol::MOTION_DEAD);
  EXPECT_EQ(nanommo::NextErrand(Content(), quests, seen, 0.0f, 0.0f)->monster,
            3u);
  mother->set_motion(nanommo::protocol::MOTION_IDLE);
  mother->set_drawn_z(-nanommo::kJoinTheFight - 1.0f);
  EXPECT_EQ(nanommo::NextErrand(Content(), quests, seen, 0.0f, 0.0f)->monster,
            3u);
}

TEST(Quests, HuntsTheNearestMonsterItsQuestAsksFor) {
  nanommo::protocol::Quests quests;
  (*quests.mutable_on())[kWebs] = 1;

  const std::optional<Errand> errand =
      nanommo::NextErrand(Content(), quests, Seen(), 0.0f, 0.0f);
  ASSERT_TRUE(errand);
  EXPECT_EQ(errand->kind, Errand::Kind::kHunt);
  EXPECT_FLOAT_EQ(errand->x, -8.0f);
  EXPECT_EQ(errand->monster, 3u);

  EXPECT_EQ(
      nanommo::NextErrand(Content(), quests, Seen(), 0.0f, 0.0f, 1)->monster,
      1u);
  EXPECT_EQ(
      nanommo::NextErrand(Content(), quests, Seen(), 0.0f, 0.0f, 2)->monster,
      3u);

  nanommo::protocol::World dead = Seen();
  for (nanommo::protocol::Monster& monster : *dead.mutable_monsters()) {
    monster.set_motion(nanommo::protocol::MOTION_DEAD);
  }
  EXPECT_FALSE(nanommo::NextErrand(Content(), quests, dead, 0.0f, 0.0f));
}

TEST(Quests, TurnsInAQuestItsDone) {
  nanommo::protocol::Quests quests;
  (*quests.mutable_on())[kWebs] = 3;

  const std::optional<Errand> errand =
      nanommo::NextErrand(Content(), quests, Seen(), 0.0f, 0.0f);
  ASSERT_TRUE(errand);
  EXPECT_EQ(errand->kind, Errand::Kind::kTurnIn);
  EXPECT_EQ(errand->quest.npc(), 7u);
  EXPECT_EQ(errand->quest.quest(), kWebs);
}

TEST(Quests, GoesToThePeopleAQuestAsksItToMeet) {
  constexpr uint32_t kFirst = 4;
  nanommo::protocol::World seen = Seen();
  const auto npc = [&](uint32_t id, uint32_t kind, float x) {
    nanommo::protocol::Npc* added = seen.add_npcs();
    added->set_id(id);
    added->set_kind(kind);
    added->set_drawn_x(x);
  };
  npc(8, 5, 4.0f);
  npc(9, 3, -6.0f);
  nanommo::protocol::Quests quests;
  (*quests.mutable_on())[kFirst] = 0b0000;
  std::optional<Errand> errand =
      nanommo::NextErrand(Content(), quests, seen, 0.0f, 0.0f);
  ASSERT_TRUE(errand);
  EXPECT_EQ(errand->kind, Errand::Kind::kHear);
  EXPECT_EQ(errand->quest.npc(), 8u);
  EXPECT_EQ(errand->quest.quest(), kFirst);

  (*quests.mutable_on())[kFirst] = 0b0001;
  EXPECT_EQ(
      nanommo::NextErrand(Content(), quests, seen, 0.0f, 0.0f)->quest.npc(),
      7u);
  EXPECT_EQ(
      nanommo::NextErrand(Content(), quests, seen, 0.0f, 0.0f, 1)->quest.npc(),
      9u);

  (*quests.mutable_on())[kFirst] = 0b1111;
  errand = nanommo::NextErrand(Content(), quests, seen, 0.0f, 0.0f);
  ASSERT_TRUE(errand);
  EXPECT_EQ(errand->kind, Errand::Kind::kTurnIn);
  EXPECT_EQ(errand->quest.npc(), 8u);
}

TEST(Quests, LeavesAQuestItsDone) {
  nanommo::protocol::Quests quests;
  quests.add_done(kWebs);

  EXPECT_FALSE(nanommo::NextErrand(Content(), quests, Seen(), 0.0f, 0.0f));
}

TEST(Quests, TellsWhenTheMonsterItHuntsIsDead) {
  nanommo::protocol::World seen = Seen();
  EXPECT_FALSE(nanommo::Dead(seen, 3));
  seen.mutable_monsters(2)->set_motion(nanommo::protocol::MOTION_DEAD);
  EXPECT_TRUE(nanommo::Dead(seen, 3));
  EXPECT_FALSE(nanommo::Dead(seen, 9));
}
