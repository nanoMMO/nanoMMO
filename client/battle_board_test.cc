#include "client/battle_board.h"

#include <cstdint>
#include <utility>
#include <vector>

#include "content/content.h"
#include "gtest/gtest.h"

TEST(BattleBoard, RanksTheFactionsByTheirKills) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::protocol::Battle battle;
  battle.set_left(600);
  using Ranking = std::vector<std::pair<uint32_t, uint32_t>>;

  // Before anyone's killed, all three, with none, in the order of their ids.
  EXPECT_EQ(nanommo::Ranked(battle, content.factions),
            (Ranking{{1, 0}, {2, 0}, {3, 0}}));

  // Victoria leads, and Concordia and Fortuna are level, in that order.
  (*battle.mutable_kills())[3] = 5;
  (*battle.mutable_kills())[2] = 2;
  (*battle.mutable_kills())[1] = 2;
  EXPECT_EQ(nanommo::Ranked(battle, content.factions),
            (Ranking{{3, 5}, {1, 2}, {2, 2}}));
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
