#include "client/ui/boss_bar.h"

#include <vector>

#include "gtest/gtest.h"

TEST(BossBar, ShowsTheBossYouPickedOrOneInAFightNearYou) {
  std::vector<nanommo::Figure> figures = {
      {.id = 1, .you = true},
      {.id = 7,
       .monster = true,
       .health = 6000,
       .max_health = 6000,
       .phase = 1,
       .position = {40.0f, 0.0f, 0.0f}},
      {.id = 8, .monster = true, .position = {2.0f, 0.0f, 0.0f}},
  };
  EXPECT_EQ(nanommo::ShownBoss(figures, 8), nullptr);

  ASSERT_NE(nanommo::ShownBoss(figures, 7), nullptr);
  EXPECT_EQ(nanommo::ShownBoss(figures, 7)->id, 7u);
  figures[1].position.x = nanommo::kBossBarReach - 1.0f;
  EXPECT_EQ(nanommo::ShownBoss(figures, 0), nullptr);
  figures[1].health = 5400;
  ASSERT_NE(nanommo::ShownBoss(figures, 0), nullptr);
  EXPECT_EQ(nanommo::ShownBoss(figures, 0)->id, 7u);

  figures[1].to = nanommo::protocol::MOTION_DEAD;
  EXPECT_EQ(nanommo::ShownBoss(figures, 7), nullptr);
}

TEST(BossBar, TellsWhereItsBossChanges) {
  nanommo::MonsterTable monsters;
  for (const uint32_t health : {100u, 60u, 30u}) {
    monsters.kinds[7].add_phases()->set_health(health);
  }
  EXPECT_EQ(nanommo::PhasesOf(monsters, 7), (std::vector<float>{0.6f, 0.3f}));
  EXPECT_TRUE(nanommo::PhasesOf(monsters, 8).empty());
}
