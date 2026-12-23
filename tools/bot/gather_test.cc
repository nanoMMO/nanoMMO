#include "tools/bot/gather.h"

#include <chrono>
#include <cstdint>
#include <optional>

#include "gtest/gtest.h"

#include "common/protocol/drops.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {
namespace {

constexpr uint32_t kYou = 7;
constexpr uint32_t kOther = 8;

protocol::Drops One(uint32_t id, float x, uint32_t owner, int storey = 0) {
  protocol::Drops news;
  protocol::GroundItem* item = news.add_items();
  item->set_id(id);
  item->set_x_cm(static_cast<int32_t>(x * 100.0f));
  item->set_owner(owner);
  item->set_storey(storey);
  item->set_gold(5);
  return news;
}

TEST(Gathering, AsksForItsLootInReachOnceASecond) {
  const auto now = Gathering::Clock::now();
  Gathering gathering;
  gathering.Take(One(1, 1.0f, kYou), now);
  EXPECT_TRUE(gathering.Reaches(kYou, {}, now));
  EXPECT_FALSE(
      gathering.Reaches(kYou, {}, now + std::chrono::milliseconds(900)));
  EXPECT_TRUE(
      gathering.Reaches(kYou, {}, now + std::chrono::milliseconds(1100)));
}

TEST(Gathering, LeavesTheRest) {
  const auto now = Gathering::Clock::now();
  Gathering gathering;
  gathering.Take(One(1, 1.0f, kOther), now);
  gathering.Take(One(2, 1.0f, 0), now);
  gathering.Take(One(3, kPromptReach + 0.2f, kYou), now);
  gathering.Take(One(4, 1.0f, kYou, 1), now);
  const auto later = now + kOwnersTime;
  EXPECT_FALSE(gathering.Reaches(kYou, {}, later));
  EXPECT_TRUE(gathering.Reaches(kYou, {.storey = 1}, later));
}

TEST(Gathering, WalksToWhatFellFartherOffOnce) {
  const auto now = Gathering::Clock::now();
  Gathering gathering;
  gathering.Take(One(1, 9.0f, kYou), now);
  gathering.Take(One(2, 6.0f, kYou), now);
  gathering.Take(One(3, 5.0f, kOther), now);
  gathering.Take(One(4, 40.0f, kYou), now);
  EXPECT_FLOAT_EQ(gathering.Next(kYou, {})->x, 6.0f);
  EXPECT_FLOAT_EQ(gathering.Next(kYou, {})->x, 9.0f);
  EXPECT_EQ(gathering.Next(kYou, {}), std::nullopt);
}

}  // namespace
}  // namespace nanommo
