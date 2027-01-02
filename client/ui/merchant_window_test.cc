#include "client/ui/merchant_window.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include "gtest/gtest.h"

#include "client/ui/theme.h"
#include "common/content/content.h"

namespace {

using Nothing = nanommo::protocol::Buy;
using Built = std::optional<nanommo::protocol::Buy>;

constexpr uint32_t kPotion = 2;
constexpr uint32_t kKitten = 31;
constexpr uint32_t kPup = 32;

nanommo::npcs::Ware Of(uint32_t item, uint32_t price) {
  nanommo::npcs::Ware ware;
  ware.set_item(item);
  ware.set_price(price);
  return ware;
}

Built ClickThrough(nanommo::MerchantWindow& window,
                   const nanommo::protocol::Inventory& bag,
                   const std::vector<float>& columns = {1060.0f}) {
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = {1280.0f, 720.0f};
  io.IniFilename = nullptr;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  nanommo::LoadFonts(nanommo::FontFolder());
  std::vector<nanommo::Figure> figures(2);
  figures[0].id = 1;
  figures[0].you = true;
  figures[1].id = 9;
  figures[1].npc = true;

  Built asked;
  const auto frame = [&](ImVec2 mouse, bool down) {
    io.DeltaTime = 1.0f / 60.0f;
    io.AddMousePosEvent(mouse.x, mouse.y);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, down);
    ImGui::NewFrame();
    asked = window.Build({.figures = figures}, bag);
    ImGui::Render();
    return asked.has_value();
  };
  frame({5.0f, 5.0f}, false);
  frame({5.0f, 5.0f}, false);
  bool done = false;
  for (int row = 0; row < 86 && !done; ++row) {
    for (const float x : columns) {
      const ImVec2 at{x, 200.0f + 6.0f * static_cast<float>(row)};
      done = done || frame(at, false) || frame(at, true) || frame(at, false);
    }
  }
  ImGui::DestroyContext();
  return asked;
}

Built ClickThrough(nanommo::MerchantWindow& window, uint32_t gold,
                   uint32_t full_slots = 0,
                   const std::vector<float>& columns = {1060.0f}) {
  nanommo::protocol::Inventory bag;
  bag.set_gold(gold);
  for (uint32_t slot = 0; slot < full_slots; ++slot) {
    (*bag.mutable_bag())[slot].set_item(999999);
  }
  return ClickThrough(window, bag, columns);
}

}  // namespace

TEST(MerchantWindow, AClickBuysWhatThePlayerHasTheGoldFor) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::MerchantWindow window(content.items);

  window.Open(9, "Merchant", {Of(kPup, 250), Of(kKitten, 150)});
  const auto asked = ClickThrough(window, 150).value_or(Nothing());
  EXPECT_EQ(asked.npc(), 9u);
  EXPECT_EQ(asked.item(), kKitten);
  EXPECT_EQ(asked.count(), 1u);
  EXPECT_TRUE(window.open());

  EXPECT_FALSE(ClickThrough(window, 149).has_value());
  EXPECT_TRUE(ClickThrough(window, 150, nanommo::kBagSlots - 1).has_value());
  EXPECT_FALSE(ClickThrough(window, 150, nanommo::kBagSlots).has_value());
}

TEST(MerchantWindow, TellsOnceWhenAPurchaseIsInTheBag) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::MerchantWindow window(content.items);
  window.Open(9, "Merchant", {Of(kKitten, 150)});
  ASSERT_TRUE(ClickThrough(window, 200).has_value());
  EXPECT_FALSE(window.TakeBought());

  nanommo::protocol::Inventory bag;
  bag.set_gold(200);
  (*bag.mutable_bag())[0].set_item(kPup);
  ClickThrough(window, bag);
  EXPECT_FALSE(window.TakeBought());

  (*bag.mutable_bag())[1].set_item(kKitten);
  bag.set_gold(50);
  ClickThrough(window, bag);
  EXPECT_TRUE(window.TakeBought());
  ClickThrough(window, bag);
  EXPECT_FALSE(window.TakeBought());
}

TEST(MerchantWindow, TheLastTabAndTheLargestAmountBuyTen) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::MerchantWindow window(content.items);
  window.Open(9, "Merchant", {Of(kPotion, 8), Of(kKitten, 150)});
  EXPECT_FALSE(ClickThrough(window, 80).has_value());

  std::vector<float> beside_the_buttons;
  beside_the_buttons.reserve(25);
  for (int column = 0; column < 25; ++column) {
    beside_the_buttons.push_back(700.0f + 12.0f * static_cast<float>(column));
  }
  EXPECT_FALSE(ClickThrough(window, 80, 0, beside_the_buttons).has_value());
  EXPECT_FALSE(ClickThrough(window, 79).has_value());
  const auto asked = ClickThrough(window, 80).value_or(Nothing());
  EXPECT_EQ(asked.item(), kPotion);
  EXPECT_EQ(asked.count(), 10u);
}

TEST(MerchantWindow, SortsWhatItSells) {
  using Counter = nanommo::MerchantWindow::Counter;
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const std::map<std::string, Counter> counters = {
      {"Sword", Counter::kWeapons},
      {"Ash Shield", Counter::kWeapons},
      {"Steel Helm", Counter::kArmor},
      {"Straw Hat", Counter::kClothes},
      {"Night Cloak", Counter::kClothes},
      {"Kitten", Counter::kCompanions},
      {"Chestnut Horse", Counter::kCompanions},
      {"Health Potion", Counter::kSupplies},
      {"Fishing Rod", Counter::kSupplies},
      {"Pickaxe", Counter::kSupplies},
      {"Bone", Counter::kMaterials},
      {"Golden Eel", Counter::kMaterials},
  };
  std::size_t found = 0;
  for (const auto& [id, item] : content.items.by_id) {
    if (const auto counter = counters.find(item.name());
        counter != counters.end()) {
      EXPECT_EQ(nanommo::CounterOf(item), counter->second) << item.name();
      ++found;
    }
  }
  EXPECT_EQ(found, counters.size());
}
