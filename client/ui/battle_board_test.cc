#include "client/ui/battle_board.h"

#include <cstdint>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/content.h"

TEST(BattleBoard, RanksTheFactionsByTheirScore) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::protocol::Battle battle;
  battle.set_left(600);
  using Ranking = std::vector<nanommo::Rank>;

  EXPECT_EQ(nanommo::Ranked(battle, content.factions),
            (Ranking{{.faction = 1}, {.faction = 2}, {.faction = 3}}));

  (*battle.mutable_score())[3] = 35;
  (*battle.mutable_kills())[3] = 10;
  (*battle.mutable_towers())[3] = 3;
  (*battle.mutable_score())[1] = 12;
  (*battle.mutable_kills())[1] = 2;
  (*battle.mutable_towers())[1] = 2;
  (*battle.mutable_score())[2] = 12;
  (*battle.mutable_kills())[2] = 12;
  EXPECT_EQ(nanommo::Ranked(battle, content.factions),
            (Ranking{{.faction = 3, .score = 35, .kills = 10, .towers = 3},
                     {.faction = 1, .score = 12, .kills = 2, .towers = 2},
                     {.faction = 2, .score = 12, .kills = 12, .towers = 0}}));
}

TEST(BattleBoard, HasEachStandardWithWhoeverHoldsIt) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::protocol::Battle battle;
  battle.set_left(600);
  using Held = std::vector<std::pair<uint32_t, uint32_t>>;

  EXPECT_EQ(nanommo::Standards(battle, content.campus),
            (Held{{1, 0}, {2, 0}, {3, 0}, {4, 0}}));

  (*battle.mutable_points())[1] = 2;
  (*battle.mutable_points())[4] = 3;
  EXPECT_EQ(nanommo::Standards(battle, content.campus),
            (Held{{1, 2}, {2, 0}, {3, 0}, {4, 3}}));
}
