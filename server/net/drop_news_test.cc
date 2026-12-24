#include "server/net/drop_news.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <vector>

#include "gtest/gtest.h"

#include "server/net/interest.h"
#include "server/world/drops.h"
#include "server/world/world.h"

namespace {
constexpr nanommo::Cell kHere{.x = 0, .z = 0};
constexpr nanommo::Cell kFar{.x = 9, .z = 0};

uint32_t Drop(nanommo::World& land, float x) {
  nanommo::Dropped dropped{.at = {.x = x},
                           .owner = 7,
                           .monster = 30,
                           .expires = std::chrono::minutes(3)};
  dropped.stack.set_item(1);
  dropped.stack.set_serial(99);
  return land.bags().drops().Add(dropped);
}
}  // namespace

TEST(DropNews, SendsADropOnce) {
  nanommo::World land;
  std::optional<nanommo::DropsTold> told;
  const uint32_t before = Drop(land, 1.0f);
  std::optional<nanommo::protocol::Drops> news = nanommo::DropNews(
      land, 1, kHere, land.bags().drops().TakeChanges(), told);
  ASSERT_TRUE(news);
  EXPECT_TRUE(news->fresh());
  ASSERT_EQ(news->items_size(), 1);
  EXPECT_EQ(news->items(0).id(), before);
  EXPECT_FALSE(nanommo::DropNews(land, 1, kHere, {}, told));

  const uint32_t after = Drop(land, 2.0f);
  Drop(land, 300.0f);
  news = nanommo::DropNews(land, 1, kHere, land.bags().drops().TakeChanges(),
                           told);
  ASSERT_TRUE(news);
  EXPECT_FALSE(news->fresh());
  ASSERT_EQ(news->items_size(), 1);
  EXPECT_EQ(news->items(0).id(), after);
  EXPECT_EQ(news->items(0).x_cm(), 200);
  EXPECT_EQ(news->items(0).owner(), 7u);
  EXPECT_EQ(news->items(0).monster(), 30u);
  EXPECT_EQ(news->items(0).stack().serial(), 0u);
}

TEST(DropNews, SaysWhoTookADropAndWhichExpired) {
  nanommo::World land;
  std::optional<nanommo::DropsTold> told;
  const uint32_t taken = Drop(land, 1.0f);
  const uint32_t expired = Drop(land, 2.0f);
  const uint32_t far = Drop(land, 300.0f);
  nanommo::DropNews(land, 1, kHere, land.bags().drops().TakeChanges(), told);

  land.bags().drops().Take(taken, 5);
  land.bags().drops().Take(far, 5);
  const std::optional<nanommo::protocol::Drops> first = nanommo::DropNews(
      land, 1, kHere, land.bags().drops().TakeChanges(), told);
  ASSERT_TRUE(first);
  ASSERT_EQ(first->taken_size(), 1);
  EXPECT_EQ(first->taken(0), taken);
  EXPECT_EQ(first->takers(0), 5u);
  EXPECT_EQ(first->gone_size(), 0);

  land.bags().drops().Step(std::chrono::minutes(3));
  const std::optional<nanommo::protocol::Drops> second = nanommo::DropNews(
      land, 1, kHere, land.bags().drops().TakeChanges(), told);
  ASSERT_TRUE(second);
  EXPECT_EQ(second->taken_size(), 0);
  ASSERT_EQ(second->gone_size(), 1);
  EXPECT_EQ(second->gone(0), expired);
}

TEST(DropNews, FollowsAPlayerFromCellToCell) {
  nanommo::World land;
  std::optional<nanommo::DropsTold> told;
  const uint32_t here = Drop(land, 1.0f);
  const uint32_t there = Drop(land, 300.0f);
  nanommo::DropNews(land, 1, kHere, land.bags().drops().TakeChanges(), told);

  std::optional<nanommo::protocol::Drops> news =
      nanommo::DropNews(land, 1, kFar, {}, told);
  ASSERT_TRUE(news);
  EXPECT_FALSE(news->fresh());
  ASSERT_EQ(news->items_size(), 1);
  EXPECT_EQ(news->items(0).id(), there);
  ASSERT_EQ(news->gone_size(), 1);
  EXPECT_EQ(news->gone(0), here);

  news = nanommo::DropNews(land, 2, kFar, {}, told);
  ASSERT_TRUE(news);
  EXPECT_TRUE(news->fresh());
}

TEST(DropNews, ForgetsWhatWasTakenWhileThePlayerWalkedAway) {
  nanommo::World land;
  std::optional<nanommo::DropsTold> told;
  const uint32_t here = Drop(land, 1.0f);
  nanommo::DropNews(land, 1, kHere, land.bags().drops().TakeChanges(), told);

  land.bags().drops().Take(here, 5);
  const std::optional<nanommo::protocol::Drops> news =
      nanommo::DropNews(land, 1, kFar, land.bags().drops().TakeChanges(), told);
  ASSERT_TRUE(news);
  EXPECT_EQ(news->taken_size(), 0);
  ASSERT_EQ(news->gone_size(), 1);
  EXPECT_EQ(news->gone(0), here);
}
