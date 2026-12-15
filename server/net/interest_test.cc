#include "server/net/interest.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

#include "gtest/gtest.h"
#include "server/world/world.h"

TEST(Interest, SendsEachPlayerWhatIsNearIt) {
  const std::map<uint32_t, nanommo::Player> players = {
      {1, {.x = 5.0f, .z = 5.0f}},
      {2, {.x = 60.0f, .z = -40.0f}},
      {3, {.x = 200.0f, .z = 5.0f}},
  };
  const std::map<uint32_t, nanommo::Monster> monsters = {
      {7, {.x = -20.0f, .z = 10.0f}},
  };
  const std::map<uint32_t, nanommo::Npc> npcs = {
      {4, {.x = 10.0f, .z = 10.0f}},
      {5, {.x = 300.0f, .z = 0.0f}},
  };

  const std::map<nanommo::Cell, nanommo::View> views =
      nanommo::Views(players, monsters, nanommo::CellsOf(npcs));

  ASSERT_EQ(views.size(), 3u);
  const nanommo::View& first = views.at(nanommo::CellOf(5.0f, 5.0f));
  EXPECT_EQ(first.here, (std::vector<uint32_t>{1}));
  EXPECT_EQ(first.players, (std::vector<uint32_t>{2, 1}));
  EXPECT_EQ(first.monsters, (std::vector<uint32_t>{7}));
  EXPECT_EQ(first.npcs, (std::vector<uint32_t>{4}));
  const nanommo::View& far = views.at(nanommo::CellOf(200.0f, 5.0f));
  EXPECT_EQ(far.players, (std::vector<uint32_t>{3}));
  EXPECT_TRUE(far.monsters.empty());
  EXPECT_TRUE(far.npcs.empty());
}

TEST(Interest, ShowsWhatHappensToThePlayersWhoGetItsCell) {
  const nanommo::Cell here = nanommo::CellOf(5.0f, 5.0f);
  EXPECT_TRUE(nanommo::Near(here, here));
  EXPECT_TRUE(nanommo::Near(here, nanommo::CellOf(60.0f, -40.0f)));
  EXPECT_FALSE(nanommo::Near(here, nanommo::CellOf(200.0f, 5.0f)));
}

TEST(Interest, WatchesTheCellsThePlayersGet) {
  const std::map<uint32_t, nanommo::Player> players = {
      {1, {.x = 5.0f, .z = 5.0f}},
      {2, {.x = 10.0f, .z = 20.0f}},
  };
  const std::set<nanommo::Cell> watched =
      nanommo::Watched(nanommo::CellsOf(players));

  // The cell they share, and two each way round it.
  EXPECT_EQ(watched.size(), 25);
  EXPECT_TRUE(watched.contains(nanommo::CellOf(5.0f, 5.0f)));
  EXPECT_TRUE(watched.contains(nanommo::CellOf(-60.0f, 90.0f)));
  EXPECT_FALSE(watched.contains(nanommo::CellOf(100.0f, 5.0f)));
  // What's in a cell that's watched is in a player's view, as the rest isn't.
  const std::map<uint32_t, nanommo::Monster> monsters = {
      {7, {.x = -60.0f, .z = 90.0f}},
      {8, {.x = 100.0f, .z = 5.0f}},
  };
  const std::map<nanommo::Cell, nanommo::View> views =
      nanommo::Views(players, monsters, {});
  EXPECT_EQ(views.at(nanommo::CellOf(5.0f, 5.0f)).monsters,
            (std::vector<uint32_t>{7}));
  EXPECT_TRUE(nanommo::Watched({}).empty());
}

TEST(Interest, FindsTheIdsInACellAndTheEightRoundIt) {
  const std::map<uint32_t, nanommo::Player> players = {
      {1, {.x = 31.0f, .z = 5.0f}},
      {2, {.x = 33.0f, .z = 5.0f}},
      {3, {.x = -20.0f, .z = 40.0f}},
      {4, {.x = 70.0f, .z = 5.0f}},
  };
  const nanommo::Cells cells = nanommo::CellsOf(players);

  // Two metres apart, across the edge of a cell, each is around the other,
  // and whoever's two cells off isn't.
  std::vector<uint32_t> around =
      nanommo::Around(cells, nanommo::CellOf(31.0f, 5.0f));
  std::ranges::sort(around);
  EXPECT_EQ(around, (std::vector<uint32_t>{1, 2, 3}));
  around = nanommo::Around(cells, nanommo::CellOf(33.0f, 5.0f));
  std::ranges::sort(around);
  EXPECT_EQ(around, (std::vector<uint32_t>{1, 2, 4}));
}
