#include "client/ui/gear_change.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/content.h"

namespace {
constexpr uint32_t kSword = 1;
constexpr uint32_t kPotion = 2;
constexpr uint32_t kTunic = 5;
constexpr uint32_t kBlade = 6;
constexpr uint32_t kShield = 7;
constexpr uint32_t kGreatsword = 23;
constexpr uint32_t kHorse = 37;

using Changes = std::vector<nanommo::GearChange>;

const nanommo::Content& Game() {
  static const nanommo::Content content =
      *nanommo::ReadContent(NANOMMO_CONTENT);
  return content;
}

nanommo::protocol::Inventory Wearing(uint32_t main, uint32_t off = 0) {
  nanommo::protocol::Inventory bag;
  (*bag.mutable_worn())[nanommo::items::SLOT_MAIN_HAND].set_item(main);
  if (off != 0) {
    (*bag.mutable_worn())[nanommo::items::SLOT_OFF_HAND].set_item(off);
  }
  return bag;
}

Changes With(const nanommo::protocol::Inventory& bag, uint32_t item) {
  nanommo::items::Stack stack;
  stack.set_item(item);
  stack.set_count(1);
  return nanommo::ChangesWith(Game(), 1, bag, stack);
}

const nanommo::GearChange* Of(const Changes& changes, std::string_view stat) {
  const auto found =
      std::ranges::find_if(changes, [stat](const nanommo::GearChange& change) {
        return change.words.ends_with(stat);
      });
  return found != changes.end() ? &*found : nullptr;
}

}  // namespace

TEST(GearChange, AddsWhatAnEmptySlotGets) {
  const Changes changes = With(Wearing(kSword), kTunic);
  ASSERT_EQ(changes.size(), 2u);
  EXPECT_EQ(changes[0].words, "+1 armor");
  EXPECT_EQ(changes[1].words, "+10 health");
  EXPECT_TRUE(nanommo::AllBetter(changes));
}

TEST(GearChange, IsNothingForTheSameItemOrWhatCannotBeWorn) {
  EXPECT_TRUE(With(Wearing(kSword, kShield), kSword).empty());
  EXPECT_TRUE(With(Wearing(kSword), kPotion).empty());
  EXPECT_TRUE(With(Wearing(kSword), 999999).empty());
  EXPECT_FALSE(nanommo::AllBetter({}));
}

TEST(GearChange, ASecondWeaponJoinsTheFirst) {
  const Changes changes = With(Wearing(kSword), kBlade);
  ASSERT_EQ(changes.size(), 1u);
  EXPECT_NE(Of(changes, "damage a second"), nullptr);
  EXPECT_TRUE(nanommo::AllBetter(changes));
}

TEST(GearChange, AWeaponForBothHandsCostsTheShield) {
  const Changes changes = With(Wearing(kSword, kShield), kGreatsword);
  const nanommo::GearChange* damage = Of(changes, "damage a second");
  const nanommo::GearChange* armor = Of(changes, "armor");
  ASSERT_TRUE(damage != nullptr && armor != nullptr);
  EXPECT_TRUE(damage->better);
  EXPECT_EQ(armor->words, "-1 armor");
  EXPECT_FALSE(armor->better);
  EXPECT_FALSE(nanommo::AllBetter(changes));
}

TEST(GearChange, AShieldTakesTheWeaponForBothHandsAway) {
  const Changes changes = With(Wearing(kGreatsword), kShield);
  const nanommo::GearChange* damage = Of(changes, "damage a second");
  ASSERT_NE(damage, nullptr);
  EXPECT_FALSE(damage->better);
}

TEST(GearChange, AHorseIsFasterThanRunning) {
  const Changes changes = With(Wearing(kSword), kHorse);
  ASSERT_EQ(changes.size(), 1u);
  EXPECT_TRUE(changes.front().better);
}
