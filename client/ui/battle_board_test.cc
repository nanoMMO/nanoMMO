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

  // Before anyone's scored, all three, with none, in the order of their ids.
  EXPECT_EQ(nanommo::Ranked(battle, content.factions),
            (Ranking{{.faction = 1}, {.faction = 2}, {.faction = 3}}));

  // Victoria leads on a tower and ten kills, and Concordia and Fortuna are
  // level, in that order, though Fortuna has killed more.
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

  // As Campus Martius opens, its wardens hold all four.
  EXPECT_EQ(nanommo::Standards(battle, content.campus),
            (Held{{1, 0}, {2, 0}, {3, 0}, {4, 0}}));

  // Fortuna's taken the Eagle, and Victoria the Boar.
  (*battle.mutable_points())[1] = 2;
  (*battle.mutable_points())[4] = 3;
  EXPECT_EQ(nanommo::Standards(battle, content.campus),
            (Held{{1, 2}, {2, 0}, {3, 0}, {4, 3}}));
}
