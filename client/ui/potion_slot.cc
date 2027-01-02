#include "client/ui/potion_slot.h"

#include <cmath>
#include <cstdint>
#include <optional>

#include <imgui.h>

#include "client/platform/key_table.h"
#include "client/ui/bag_window.h"
#include "client/ui/hotbar.h"
#include "client/ui/key_names.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/pages.h"
#include "client/ui/theme.h"
#include "server/world/inventory.h"

namespace nanommo {

std::optional<items::Stack> PotionShown(const ItemTable& items,
                                        const protocol::Inventory& carried,
                                        int missing) {
  const std::optional<uint32_t> slot = PotionFor(
      items, carried, missing, [](uint32_t, uint32_t) { return true; });
  if (!slot) {
    return std::nullopt;
  }
  items::Stack potion = carried.bag().at(*slot);
  potion.set_count(0);
  for (const auto& [at, stack] : carried.bag()) {
    if (stack.item() == potion.item()) {
      potion.set_count(potion.count() + stack.count());
    }
  }
  return potion;
}

bool BuildPotionSlot(const ItemTable& items,
                     const std::optional<items::Stack>& potion,
                     const Box& hotbar) {
  const float side = Ui(looks::kSkillSlot);
  const float around = Ui(Hotbar::kPadding);
  const ImVec2 corner{hotbar.max.x, hotbar.max.y - side - 2.0f * around};
  ImGui::SetNextWindowPos(corner, ImGuiCond_Always);
  ImGui::SetNextWindowSize({side + 2.0f * around, side + 2.0f * around});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
  ImGui::Begin("Potion", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav |
                   ImGuiWindowFlags_NoFocusOnAppearing |
                   ImGuiWindowFlags_NoSavedSettings);
  ImGui::PopStyleVar();
  const ImVec2 min{corner.x + around, corner.y + around};
  const ImVec2 max{min.x + side, min.y + side};
  ImGui::SetCursorScreenPos(min);
  const bool clicked = ImGui::InvisibleButton("##drink", {side, side});
  const bool hovered = potion && ImGui::IsItemHovered();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ImU32 edge =
      hovered ? looks::InkFor(colors::kGold, looks::Ground::kInk) : 0;
  looks::DrawSkillBlock(
      draw, min, max,
      {.key = KeyName(Action::kDrink), .holds_item = potion.has_value()}, edge);
  if (potion) {
    looks::DrawItem(draw, min, max, potion->item(),
                    std::lerp(0.88f, 1.0f, looks::Stirred()), potion->count());
  }
  if (hovered) {
    StackTooltip(items, *potion);
  }
  FadeWhenLeftAlone();
  ImGui::End();
  return clicked && potion;
}

void DrawPotionDisc(const items::Stack& potion, const Circle& disc, bool held) {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const ImVec2 centre{disc.centre.x, disc.centre.y};
  looks::DrawSkillDisc(draw, centre, disc.radius, {}, held);
  const float half = 0.68f * disc.radius;
  looks::DrawItem(draw, {centre.x - half, centre.y - half},
                  {centre.x + half, centre.y + half}, potion.item(), 1.0f,
                  potion.count());
}

}  // namespace nanommo
