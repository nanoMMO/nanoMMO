#include "client/ui/merchant_window.h"

#include <cstdint>
#include <optional>
#include <vector>

#include <imgui.h>
#include "gtest/gtest.h"

#include "client/ui/theme.h"
#include "common/content/content.h"

namespace {

using Built = std::optional<nanommo::protocol::Buy>;

// Clicks down the window's column of buttons, a few points at a time, with the
// gold in the bag, until a click asks for something, or nothing, when no click
// does. ImGui has nothing to draw on, and lays each frame out as the game's.
Built ClickThrough(nanommo::MerchantWindow& window, uint32_t gold,
                   uint32_t full_slots = 0) {
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = {1280.0f, 720.0f};
  io.IniFilename = nullptr;
  // The fonts' atlas makes its textures as it goes, which nothing uploads.
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  nanommo::LoadFonts(nanommo::FontFolder());
  std::vector<nanommo::Figure> figures(2);
  figures[0].id = 1;
  figures[0].you = true;
  figures[1].id = 9;
  figures[1].npc = true;
  nanommo::protocol::Inventory bag;
  bag.set_gold(gold);
  for (uint32_t slot = 0; slot < full_slots; ++slot) {
    (*bag.mutable_bag())[slot].set_item(999999);
  }

  Built asked;
  const auto frame = [&](ImVec2 mouse, bool down) {
    io.DeltaTime = 1.0f / 60.0f;
    io.AddMousePosEvent(mouse.x, mouse.y);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, down);
    ImGui::NewFrame();
    asked = window.Build(figures, bag);
    ImGui::Render();
    return asked.has_value();
  };
  // A window that fits what's in it shows from its second frame.
  frame({5.0f, 5.0f}, false);
  frame({5.0f, 5.0f}, false);
  bool done = false;
  for (float y = 200.0f; y < 720.0f && !done; y += 6.0f) {
    const ImVec2 at{745.0f, y};
    done = frame(at, false) || frame(at, true) || frame(at, false);
  }
  ImGui::DestroyContext();
  return asked;
}

}  // namespace

TEST(MerchantWindow, AClickBuysWhatThePlayerHasTheGoldFor) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const auto& sells = content.npcs.kinds.at(2).sells();
  ASSERT_GE(sells.size(), 2);
  nanommo::MerchantWindow window(content.items);

  // The second of them, when the first costs more than there is.
  std::vector<nanommo::npcs::Ware> wares(2);
  wares[0].set_item(sells[1].item());
  wares[0].set_price(250);
  wares[1].set_item(sells[0].item());
  wares[1].set_price(150);
  window.Open(9, "Merchant", wares);
  const Built asked = ClickThrough(window, 150);
  ASSERT_TRUE(asked.has_value());
  EXPECT_EQ(asked->npc(), 9u);
  EXPECT_EQ(asked->item(), sells[0].item());
  EXPECT_TRUE(window.open());

  // And neither, with a coin less.
  EXPECT_FALSE(ClickThrough(window, 149).has_value());
  EXPECT_TRUE(ClickThrough(window, 150, nanommo::kBagSlots - 1).has_value());
  EXPECT_FALSE(ClickThrough(window, 150, nanommo::kBagSlots).has_value());
}
