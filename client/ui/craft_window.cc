#include "client/ui/craft_window.h"

#include <algorithm>
#include <cstdint>

#include <imgui.h>

#include "client/i18n/names.h"
#include "client/ui/bag_window.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// In points, at a scale of one. The bar clears the hotbar's two rows.
constexpr float kBarWidth = 300.0f;
constexpr float kBarHeight = 18.0f;
constexpr float kBarAbove = 230.0f;

}  // namespace

uint32_t HowMany(const protocol::Inventory& bag, uint32_t item) {
  uint32_t count = 0;
  for (const auto& [slot, stack] : bag.bag()) {
    if (stack.item() == item) {
      count += CountOf(stack);
    }
  }
  return count;
}

bool CanMake(const recipes::Recipe& recipe, const protocol::Inventory& bag,
             int level) {
  return level >= static_cast<int>(recipe.level()) &&
         std::ranges::all_of(
             recipe.inputs(), [&bag](const recipes::ItemCount& input) {
               return HowMany(bag, input.item()) >= input.count();
             });
}

float MadeShare(const recipes::Recipe& recipe, uint32_t done) {
  const float whole = 1000.0f * static_cast<float>(recipe.seconds());
  return whole > 0.0f ? std::min(static_cast<float>(done) / whole, 1.0f) : 1.0f;
}

void CraftWindow::DrawProgress(const protocol::Crafting& making) const {
  const auto recipe = content_.recipes.find(making.recipe());
  if (recipe == content_.recipes.end()) {
    return;
  }
  const auto item = content_.items.by_id.find(recipe->second.output().item());
  const char* name =
      item != content_.items.by_id.end() ? NameOf(item->second) : "";
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  const float width = Ui(kBarWidth);
  const ImVec2 min{(display.x - width) / 2.0f, display.y - Ui(kBarAbove)};
  const ImVec2 max{min.x + width, min.y + Ui(kBarHeight)};
  const float around = Ui(10.0f);
  DrawPanel(draw, {min.x - around, min.y - around},
            {max.x + around, max.y + around});
  DrawBar(draw, min, max, MadeShare(recipe->second, making.done()),
          colors::kFlame, colors::kCrimson, name);
}

}  // namespace nanommo
