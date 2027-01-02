#include "client/ui/potion_slot.h"

#include <cstdint>

#include "gtest/gtest.h"

#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace {

TEST(PotionSlot, CountsAllStacksOfThePotionAtHand) {
  const nanommo::ItemTable items = *nanommo::ParseItems(R"pb(
    items {
      id: 1
      name: "Minor"
      use { heal: 20 }
    }
    items {
      id: 2
      name: "Health"
      use { heal: 40 }
    }
  )pb");
  nanommo::protocol::Inventory carried;
  const auto put = [&carried](uint32_t slot, uint32_t item, uint32_t count) {
    nanommo::items::Stack& stack = (*carried.mutable_bag())[slot];
    stack.set_item(item);
    stack.set_count(count);
  };
  put(0, 2, 10);
  put(3, 1, 4);
  put(7, 2, 3);

  const auto shown = [&](int missing) {
    return nanommo::PotionShown(items, carried, missing)
        .value_or(nanommo::items::Stack());
  };
  EXPECT_EQ(shown(60).item(), 2u);
  EXPECT_EQ(shown(60).count(), 13u);
  EXPECT_EQ(shown(10).item(), 1u);
  EXPECT_FALSE(nanommo::PotionShown(items, {}, 60).has_value());
}

}  // namespace
