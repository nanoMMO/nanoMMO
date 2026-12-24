#include "client/figures/nameplates.h"

#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "common/protocol/nanommo.pb.h"

TEST(Nameplates, LeaveTheDeadMonstersBare) {
  nanommo::Figure skeleton{.name = "Skeleton", .monster = true};
  EXPECT_TRUE(nanommo::HasNameplate(skeleton));
  skeleton.to = nanommo::protocol::MOTION_DEAD;
  EXPECT_FALSE(nanommo::HasNameplate(skeleton));

  nanommo::Figure alice{.name = "alice", .to = nanommo::protocol::MOTION_DEAD};
  EXPECT_TRUE(nanommo::HasNameplate(alice));
  alice.dissolve = 1.0f;
  EXPECT_FALSE(nanommo::HasNameplate(alice));

  EXPECT_FALSE(nanommo::HasNameplate(nanommo::Figure{.monster = true}));
}

TEST(Nameplates, FadeTheEmblemOfAPlayerFromTheMomentOfDeath) {
  nanommo::Figure alice{.name = "alice", .to_time = 9.0f};
  EXPECT_FLOAT_EQ(nanommo::EmblemShown(alice), 1.0f);
  alice.to = nanommo::protocol::MOTION_DEAD;
  alice.to_time = 0.0f;
  EXPECT_FLOAT_EQ(nanommo::EmblemShown(alice), 1.0f);
  alice.to_time = 0.25f;
  EXPECT_FLOAT_EQ(nanommo::EmblemShown(alice), 0.5f);
  alice.to_time = 2.0f;
  EXPECT_FLOAT_EQ(nanommo::EmblemShown(alice), 0.0f);
}

TEST(Nameplates, MarkTheSwornAndTheHeraldsInTheirFactionsColours) {
  constexpr Color kGold{232, 197, 71, 255};
  const nanommo::Figure alice{
      .name = "alice", .faction = 2, .faction_color = kGold};
  const nanommo::Figure herald{.name = "Herald of Fortuna",
                               .faction = 2,
                               .faction_color = kGold,
                               .npc = true};
  ASSERT_TRUE(nanommo::FactionMark(alice).has_value());
  EXPECT_EQ(nanommo::FactionMark(alice)->r, kGold.r);
  EXPECT_TRUE(nanommo::FactionMark(herald).has_value());

  EXPECT_FALSE(nanommo::FactionMark(nanommo::Figure{.name = "bob"}));
  EXPECT_FALSE(
      nanommo::FactionMark(nanommo::Figure{.name = "carol", .faction = 9}));
}
