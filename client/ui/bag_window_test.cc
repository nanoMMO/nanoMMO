#include "client/ui/bag_window.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include "gtest/gtest.h"

#include "client/ui/theme.h"
#include "common/content/content.h"
#include "common/protocol/places.h"

namespace {
nanommo::ItemTable Items() {
  return nanommo::ReadContent(NANOMMO_CONTENT)->items;
}

nanommo::items::Stack Of(uint32_t item, uint32_t count = 1) {
  nanommo::items::Stack stack;
  stack.set_item(item);
  stack.set_count(count);
  return stack;
}

constexpr uint32_t kSword = 1;
constexpr uint32_t kPotion = 2;
constexpr uint32_t kTunic = 5;
constexpr uint32_t kBlade = 6;
constexpr uint32_t kGreatsword = 23;

class Drag {
 public:
  Drag() : items_(Items()), window_(items_) {
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = {1920.0f, 1080.0f};
    io.IniFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    nanommo::LoadFonts(nanommo::FontFolder());
    nanommo::ApplyTheme(1.0f);
    *window_.mutable_visible() = true;
    (*bag_.mutable_bag())[0] = Of(kPotion, 4);
    (*bag_.mutable_bag())[1] = Of(kTunic);
  }
  ~Drag() { ImGui::DestroyContext(context_); }

  void Frame(ImVec2 mouse, bool down) {
    ImGuiIO& io = ImGui::GetIO();
    io.DeltaTime = 1.0f / 60.0f;
    io.AddMousePosEvent(mouse.x, mouse.y);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, down);
    ImGui::NewFrame();
    if (std::optional<nanommo::protocol::ItemAction> asked =
            window_.Build(bag_)) {
      asked_ = std::move(asked);
    }
    ImGui::SetNextWindowPos({100.0f, 100.0f});
    ImGui::Begin("trade");
    ImGui::InvisibleButton("place", {60.0f, 60.0f});
    if (ImGui::BeginDragDropTarget()) {
      if (std::optional<nanommo::protocol::Place> from =
              nanommo::AcceptItem()) {
        offered_ = std::move(from);
      }
      ImGui::EndDragDropTarget();
    }
    trade_ = {(ImGui::GetItemRectMin().x + ImGui::GetItemRectMax().x) / 2.0f,
              (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) / 2.0f};
    ImGui::End();
    ImGui::Render();
  }

  ImVec2 Slot(uint32_t slot) {
    Frame({1.0f, 1.0f}, false);
    Frame({1.0f, 1.0f}, false);
    const ImGuiWindow* sheet = ImGui::FindWindowByName("##Bag");
    ImGuiID wanted =
        ImHashStr("##slot", 0, ImHashData(&slot, sizeof(slot), sheet->ID));
    for (float y = sheet->Pos.y; y < sheet->Pos.y + sheet->Size.y; y += 20.0f) {
      for (float x = sheet->Pos.x; x < sheet->Pos.x + sheet->Size.x;
           x += 20.0f) {
        Frame({x, y}, false);
        if (ImGui::GetCurrentContext()->HoveredId == wanted) {
          return {x, y};
        }
      }
    }
    ADD_FAILURE() << "no slot " << slot;
    return {};
  }

  void Go(ImVec2 from, ImVec2 to) {
    Frame(from, false);
    Frame(from, true);
    for (int i = 1; i <= 10; ++i) {
      const float share = static_cast<float>(i) / 10.0f;
      Frame(
          {from.x + share * (to.x - from.x), from.y + share * (to.y - from.y)},
          true);
    }
    Frame(to, false);
    Frame(to, false);
  }

  ImVec2 trade() const { return trade_; }
  const std::optional<nanommo::protocol::ItemAction>& asked() const {
    return asked_;
  }
  const std::optional<nanommo::protocol::Place>& offered() const {
    return offered_;
  }

 private:
  ImGuiContext* context_ = ImGui::CreateContext();
  nanommo::ItemTable items_;
  nanommo::BagWindow window_;
  nanommo::protocol::Inventory bag_;
  std::optional<nanommo::protocol::ItemAction> asked_;
  std::optional<nanommo::protocol::Place> offered_;
  ImVec2 trade_;
};

}  // namespace

TEST(BagWindow, SaysWhatAnItemIsAndWhatItAdds) {
  nanommo::items::Stack blade = Of(kBlade);
  nanommo::items::Modifier* roll = blade.add_rolls();
  roll->set_stat(nanommo::items::STAT_DAMAGE);
  roll->set_amount(3);
  EXPECT_EQ(nanommo::ItemLines(Items(), blade),
            (std::vector<std::string>{"Ash Blade  rare",
                                      "20 damage every 2 s, 1.8 m reach",
                                      "+3 damage, rolled"}));
  EXPECT_EQ(
      nanommo::ItemLines(Items(), Of(kTunic)),
      (std::vector<std::string>{"Leather Tunic", "+1 armor", "+10 health"}));
  EXPECT_EQ(
      nanommo::ItemLines(Items(), Of(kPotion, 3)),
      (std::vector<std::string>{"Health Potion", "Heals 40, one every 10 s"}));
  EXPECT_EQ(nanommo::ItemLines(Items(), Of(99)),
            (std::vector<std::string>{"An item this client doesn't know"}));
}

TEST(BagWindow, TheSlotGivesWayToWhatAnItemDoes) {
  EXPECT_EQ(nanommo::FootLines(Items(), Of(kSword), false),
            (std::vector<std::string>{"Sword", "main hand",
                                      "15 damage every 2 s, 1.6 m reach"}));
  nanommo::items::Stack greatsword = Of(kGreatsword);
  nanommo::items::Modifier* roll = greatsword.add_rolls();
  roll->set_stat(nanommo::items::STAT_DAMAGE);
  roll->set_amount(3);
  EXPECT_EQ(nanommo::FootLines(Items(), greatsword, false),
            (std::vector<std::string>{
                "Greatsword  uncommon", "38 damage every 2.6 s, 2.6 m reach",
                "+3 damage, rolled", "Takes both hands"}));
  EXPECT_EQ(nanommo::FootLines(Items(), Of(kPotion), true).back(),
            "Offered in the trade");
}

TEST(BagWindow, NamesTheRarityOfARoll) {
  // Ash Blade rolls 0 to 5 damage
  const std::vector<std::pair<int, std::string>> cases = {
      {0, "common"}, {1, "uncommon"}, {3, "rare"}, {5, "epic"}};
  for (const auto& [amount, word] : cases) {
    nanommo::items::Stack blade = Of(kBlade);
    nanommo::items::Modifier* roll = blade.add_rolls();
    roll->set_stat(nanommo::items::STAT_DAMAGE);
    roll->set_amount(amount);
    EXPECT_EQ(nanommo::ItemLines(Items(), blade).front(), "Ash Blade  " + word);
  }
}

TEST(BagWindow, DoubleClickUsesWearsOrTakesOff) {
  nanommo::protocol::Inventory bag;
  (*bag.mutable_bag())[0] = Of(kPotion, 3);
  (*bag.mutable_bag())[1] = Of(kTunic);
  (*bag.mutable_worn())[nanommo::items::SLOT_MAIN_HAND] = Of(kSword);

  const std::optional<nanommo::protocol::ItemAction> drink =
      nanommo::QuickAction(Items(), bag, nanommo::InBag(0));
  ASSERT_TRUE(drink && drink->has_use());
  EXPECT_EQ(drink->use(), 0u);

  const std::optional<nanommo::protocol::ItemAction> wear =
      nanommo::QuickAction(Items(), bag, nanommo::InBag(1));
  ASSERT_TRUE(wear && wear->has_move());
  EXPECT_EQ(wear->move().to().worn(), nanommo::items::SLOT_BODY);

  const std::optional<nanommo::protocol::ItemAction> off = nanommo::QuickAction(
      Items(), bag, nanommo::Worn(nanommo::items::SLOT_MAIN_HAND));
  ASSERT_TRUE(off && off->has_move());
  EXPECT_EQ(off->move().to().bag(), 2u);
  EXPECT_FALSE(nanommo::QuickAction(Items(), bag, nanommo::InBag(5)));
}

TEST(BagWindow, WearsASecondWeaponInTheOffHandUnlessOneTakesBoth) {
  const auto wears = [](uint32_t held, uint32_t item) {
    nanommo::protocol::Inventory bag;
    (*bag.mutable_bag())[0] = Of(item);
    (*bag.mutable_worn())[nanommo::items::SLOT_MAIN_HAND] = Of(held);
    return nanommo::QuickAction(Items(), bag, nanommo::InBag(0))
        ->move()
        .to()
        .worn();
  };
  EXPECT_EQ(wears(kSword, kBlade), nanommo::items::SLOT_OFF_HAND);
  EXPECT_EQ(wears(kSword, kGreatsword), nanommo::items::SLOT_MAIN_HAND);
  EXPECT_EQ(wears(kGreatsword, kSword), nanommo::items::SLOT_MAIN_HAND);
  EXPECT_EQ(nanommo::ItemLines(Items(), Of(kGreatsword)).back(),
            "Takes both hands");
}

TEST(BagWindow, FindsTheFirstEmptySlot) {
  nanommo::protocol::Inventory bag;
  EXPECT_EQ(nanommo::FirstEmptySlot(bag), 0u);
  for (uint32_t slot = 0; slot < nanommo::kBagSlots; ++slot) {
    if (slot != 7) {
      (*bag.mutable_bag())[slot] = Of(kPotion);
    }
  }
  EXPECT_EQ(nanommo::FirstEmptySlot(bag), 7u);
  (*bag.mutable_bag())[7] = Of(kPotion);
  EXPECT_EQ(nanommo::FirstEmptySlot(bag), std::nullopt);
}

TEST(BagWindow, DragsAnItemToAnotherSlot) {
  Drag drag;
  const ImVec2 from = drag.Slot(0);
  drag.Go(from, drag.Slot(8));
  ASSERT_TRUE(drag.asked() && drag.asked()->has_move());
  EXPECT_EQ(drag.asked()->move().from().bag(), 0u);
  EXPECT_EQ(drag.asked()->move().to().bag(), 8u);
  EXPECT_FALSE(drag.offered());
}

TEST(BagWindow, DragsAnItemIntoATrade) {
  Drag drag;
  const ImVec2 from = drag.Slot(1);
  drag.Go(from, drag.trade());
  ASSERT_TRUE(drag.offered().has_value());
  EXPECT_EQ(drag.offered()->bag(), 1u);
  EXPECT_FALSE(drag.asked());
}

TEST(BagWindow, AsksBeforeItDropsAnItemDraggedOntoTheGround) {
  Drag drag;
  drag.Go(drag.Slot(1), {600.0f, 900.0f});
  EXPECT_FALSE(drag.asked());
  EXPECT_FALSE(drag.offered());
  const ImGuiWindow* question = ImGui::FindWindowByName("Drop?");
  ASSERT_NE(question, nullptr);
  EXPECT_TRUE(question->Active);
}
