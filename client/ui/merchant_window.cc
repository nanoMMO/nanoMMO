#include "client/ui/merchant_window.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/bag_window.h"
#include "client/ui/theme.h"
#include "server/world/inventory.h"

namespace nanommo {

namespace {

// In points: an item's picture, and where the names and the buttons start from
// the window's left, so that they line up whatever the names.
constexpr float kPicture = 52.0f;
constexpr float kNames = 82.0f;
constexpr float kButtons = 250.0f;

// In metres, how far the player walks from the merchant before the window
// closes.
constexpr float kLeave = 6.0f;

std::string GoldText(uint32_t gold) {
  return absl::Substitute(TrN("$0 gold", "$0 gold", gold), gold);
}

}  // namespace

void MerchantWindow::Open(uint32_t npc, std::string name,
                          std::vector<npcs::Ware> sells) {
  npc_ = npc;
  name_ = std::move(name);
  sells_ = std::move(sells);
}

std::optional<protocol::Buy> MerchantWindow::Build(
    const std::vector<Figure>& figures, const protocol::Inventory& bag) {
  if (!npc_) {
    return std::nullopt;
  }
  // Walking away from the merchant closes the window, as it does a trainer's.
  if (WalkedAway(figures, *npc_, kLeave)) {
    npc_.reset();
    return std::nullopt;
  }
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x / 2, display.y * 0.6f},
                          ImGuiCond_Appearing, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({Ui(370.0f), 0.0f});
  bool open = true;
  BeginPanel(name_.c_str(), &open,
             ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
  ImGui::TextWrapped("%s", Tr("Take your time, and tell me what you like."));
  ImGui::Separator();
  std::optional<protocol::Buy> buy;
  for (const npcs::Ware& ware : sells_) {
    const auto item = items_.by_id.find(ware.item());
    // One from a newer server, which this client can't show.
    if (item == items_.by_id.end()) {
      continue;
    }
    ImGui::PushID(static_cast<int>(ware.item()));
    items::Stack one;
    one.set_item(ware.item());
    const float top = ImGui::GetCursorPosY();
    const float picture = Ui(kPicture);
    StackSlot(items_, &one, picture);
    // The name over the price, both beside the middle of the picture.
    const float line = ImGui::GetTextLineHeightWithSpacing();
    ImGui::SetCursorPos({Ui(kNames), top + (picture / 2.0f) - line});
    ImGui::TextUnformatted(NameOf(item->second));
    const bool enough = bag.gold() >= ware.price();
    const bool fits = Inventory(bag).Add(items_, one) == 0;
    ImGui::SetCursorPos({Ui(kNames), top + (picture / 2.0f)});
    ImGui::TextColored(
        ImGui::ColorConvertU32ToFloat4(enough ? colors::kGold : colors::kFaint),
        "%s", GoldText(ware.price()).c_str());
    ImGui::SetCursorPos(
        {Ui(kButtons), top + ((picture - ImGui::GetFrameHeight()) / 2.0f)});
    if (GameButton("Buy", Ui(90.0f), true, enough && fits)) {
      buy.emplace();
      buy->set_npc(*npc_);
      buy->set_item(ware.item());
    }
    if (!(enough && fits) &&
        ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
      ImGui::SetTooltip("%s",
                        enough ? Tr("Your bag is full. Make room for it first.")
                               : Tr("You haven't that much gold."));
    }
    ImGui::SetCursorPosY(top + picture + Ui(6.0f));
    ImGui::Dummy({0.0f, 0.0f});
    ImGui::PopID();
  }
  ImGui::Separator();
  ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(colors::kGold),
                     ICON_FA_COINS " %s", GoldText(bag.gold()).c_str());
  EndPanel();
  if (!open) {
    npc_.reset();
  }
  return buy;
}

}  // namespace nanommo
