#include "client/ui/worth.h"

#include <cstdint>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "server/world/walking.h"

namespace {
constexpr uint32_t kSword = 1;
constexpr uint32_t kTunic = 5;
constexpr uint32_t kHorse = 37;

const nanommo::Content& Game() {
  static const nanommo::Content content =
      *nanommo::ReadContent(NANOMMO_CONTENT);
  return content;
}

nanommo::Worth Of(const nanommo::protocol::Inventory& bag, int level = 1) {
  return nanommo::WorthOf(Game().items, Game().skills, level, bag);
}

void Wear(nanommo::protocol::Inventory& bag, nanommo::items::Slot slot,
          uint32_t item) {
  (*bag.mutable_worn())[slot].set_item(item);
}

}  // namespace

TEST(Worth, IsNoBlowWithBareHands) {
  const nanommo::Worth worth = Of({});
  EXPECT_TRUE(worth.swings.empty());
  EXPECT_FLOAT_EQ(worth.damage_a_second, 0.0f);
  EXPECT_FLOAT_EQ(worth.reach, 0.0f);
  EXPECT_FLOAT_EQ(worth.runs, nanommo::kRunSpeed);
  EXPECT_FALSE(worth.rides);
}

TEST(Worth, HasASwingForEachOfTheChainOnSpace) {
  nanommo::protocol::Inventory bag;
  Wear(bag, nanommo::items::SLOT_MAIN_HAND, kSword);
  const nanommo::Worth worth = Of(bag);
  ASSERT_FALSE(worth.swings.empty());
  EXPECT_GT(worth.damage_a_second, 0.0f);
  EXPECT_FLOAT_EQ(worth.reach, Game().items.by_id.at(kSword).weapon().reach());
  const nanommo::Worth later = Of(bag, 10);
  ASSERT_EQ(later.swings.size(), worth.swings.size());
  EXPECT_GT(later.swings.front(), worth.swings.front());
}

TEST(Worth, AddsWhatsWornAndWhatItRolled) {
  nanommo::protocol::Inventory bag;
  Wear(bag, nanommo::items::SLOT_MAIN_HAND, kSword);
  const int plain = Of(bag).swings.front();
  nanommo::items::Modifier* roll =
      (*bag.mutable_worn())[nanommo::items::SLOT_MAIN_HAND].add_rolls();
  roll->set_stat(nanommo::items::STAT_DAMAGE);
  roll->set_amount(20);
  EXPECT_GT(Of(bag).swings.front(), plain);

  Wear(bag, nanommo::items::SLOT_BODY, kTunic);
  EXPECT_EQ(Of(bag).armor, 1);
  EXPECT_EQ(Of(bag).health, 10);
}

TEST(Worth, RunsAsFastAsTheHorse) {
  nanommo::protocol::Inventory bag;
  Wear(bag, nanommo::items::SLOT_MOUNT, kHorse);
  EXPECT_TRUE(Of(bag).rides);
  EXPECT_FLOAT_EQ(Of(bag).runs, Game().items.by_id.at(kHorse).mount().run());
}
