#include "client/figures/item_previews.h"

#include "gtest/gtest.h"

#include "common/content/content.h"

TEST(ItemPreviews, HaveAModelForEachItemOfTheGame) {
  const auto content = nanommo::ReadContent(NANOMMO_CONTENT);
  ASSERT_TRUE(content.ok()) << content.status();
  for (const auto& [id, item] : content->items.by_id) {
    EXPECT_TRUE(nanommo::HasPreview(item)) << item.name();
  }
  EXPECT_FALSE(nanommo::HasPreview(nanommo::items::Item()));
}

TEST(ItemPreviews, TurnAnItemByWhereItsWorn) {
  nanommo::items::Item item;
  const nanommo::ItemView held = nanommo::ViewOf(item);
  item.mutable_equip()->set_slot(nanommo::items::SLOT_BACK);
  EXPECT_FLOAT_EQ(nanommo::ViewOf(item).turn, 180.0f);
  item.mutable_equip()->set_slot(nanommo::items::SLOT_FEET);
  const nanommo::ItemView shoes = nanommo::ViewOf(item);
  EXPECT_GT(shoes.turn, 60.0f);
  EXPECT_NE(shoes, held);
  item.mutable_look()->mutable_pet()->set_height(0.3f);
  EXPECT_NE(nanommo::ViewOf(item), shoes);
}
