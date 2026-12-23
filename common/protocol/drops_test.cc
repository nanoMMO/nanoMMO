#include "common/protocol/drops.h"

#include <chrono>
#include <cstdint>
#include <vector>

#include "gtest/gtest.h"

namespace {
nanommo::protocol::Drops One(uint32_t id, uint32_t owner, uint32_t age) {
  nanommo::protocol::Drops news;
  nanommo::protocol::GroundItem* item = news.add_items();
  item->set_id(id);
  item->set_owner(owner);
  item->set_age(age);
  return news;
}
}  // namespace

TEST(SeenDrops, AreOthersToTakeAfterTheOwnersTime) {
  const auto now = nanommo::SeenDrops::Clock::now();
  nanommo::SeenDrops drops;
  drops.Take(One(1, 7, 100), now);
  const nanommo::SeenDrop& drop = drops.all().at(1);
  const auto free = now + std::chrono::seconds(50);
  EXPECT_TRUE(nanommo::MayTake(drop, 7, now));
  EXPECT_FALSE(nanommo::MayTake(drop, 8, free - std::chrono::milliseconds(1)));
  EXPECT_TRUE(nanommo::MayTake(drop, 8, free));

  drops.Take(One(2, 0, 0), now);
  EXPECT_TRUE(nanommo::MayTake(drops.all().at(2), 8, now));
}

TEST(SeenDrops, SayWhoTookThem) {
  const auto now = nanommo::SeenDrops::Clock::now();
  nanommo::SeenDrops drops;
  drops.Take(One(1, 7, 0), now);
  drops.Take(One(2, 7, 0), now);
  nanommo::protocol::Drops news;
  news.add_taken(1);
  news.add_takers(9);
  news.add_taken(40);
  news.add_takers(9);
  news.add_gone(2);
  drops.Take(news, now);
  EXPECT_TRUE(drops.all().empty());
  const std::vector<nanommo::SeenDrops::Taken> taken = drops.TakeTaken();
  ASSERT_EQ(taken.size(), 1u);
  EXPECT_EQ(taken[0].drop.item.id(), 1u);
  EXPECT_EQ(taken[0].taker, 9u);
  EXPECT_TRUE(drops.TakeTaken().empty());
}

TEST(SeenDrops, StartOverInAnotherLand) {
  const auto now = nanommo::SeenDrops::Clock::now();
  nanommo::SeenDrops drops;
  drops.Take(One(1, 7, 0), now);
  drops.Take(One(2, 7, 0), now);
  EXPECT_EQ(drops.all().size(), 2u);
  nanommo::protocol::Drops news = One(3, 7, 0);
  news.set_fresh(true);
  drops.Take(news, now);
  ASSERT_EQ(drops.all().size(), 1u);
  EXPECT_TRUE(drops.all().contains(3));
}
