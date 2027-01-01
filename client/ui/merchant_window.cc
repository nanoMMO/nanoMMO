#include "client/ui/merchant_window.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/bag_window.h"
#include "client/ui/looks/pages.h"
#include "client/ui/shelf.h"
#include "client/ui/theme.h"
#include "server/world/inventory.h"

namespace nanommo {

namespace {

using Counter = MerchantWindow::Counter;

constexpr std::array<uint32_t, 3> kAmounts = {1, 5, 10};

const char* NameOf(Counter counter) {
  switch (counter) {
    case Counter::kWeapons:
      return Tr("Weapons");
    case Counter::kArmor:
      return Tr("Armor");
    case Counter::kClothes:
      return Tr("Clothes");
    case Counter::kCompanions:
      return Tr("Pets and mounts");
    case Counter::kSupplies:
      return Tr("Supplies");
    case Counter::kMaterials:
      return Tr("Materials");
  }
  return "";
}

std::string GoldText(uint64_t gold) {
  return absl::Substitute(TrN("$0 aureus", "$0 aurei", gold), gold);
}

}  // namespace

MerchantWindow::Counter CounterOf(const items::Item& item) {
  const items::Slot slot = item.equip().slot();
  if (item.has_weapon() || slot == items::SLOT_OFF_HAND) {
    return Counter::kWeapons;
  }
  if (slot == items::SLOT_PET || slot == items::SLOT_MOUNT) {
    return Counter::kCompanions;
  }
  if (item.has_use() || item.has_rod() || item.has_tool()) {
    return Counter::kSupplies;
  }
  if (!item.has_equip()) {
    return Counter::kMaterials;
  }
  return item.equip().modifiers().empty() ? Counter::kClothes : Counter::kArmor;
}

void MerchantWindow::Open(uint32_t npc, std::string name,
                          std::vector<npcs::Ware> sells) {
  npc_ = npc;
  name_ = std::move(name);
  counters_.clear();
  for (npcs::Ware& ware : sells) {
    if (const auto item = items_.by_id.find(ware.item());
        item != items_.by_id.end()) {
      counters_[CounterOf(item->second)].push_back(std::move(ware));
    }
  }
  picked_ = counters_.empty() ? Counter::kWeapons : counters_.begin()->first;
  amount_ = 1;
}

int MerchantWindow::LargestCounter() const {
  std::size_t most = 0;
  for (const auto& [counter, wares] : counters_) {
    most = std::max(most, wares.size());
  }
  return static_cast<int>(most);
}

void MerchantWindow::BuildTabs() {
  const float gap = Ui(10.0f);
  const float right =
      ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
  for (const auto& [counter, wares] : counters_) {
    const char* name = NameOf(counter);
    if (counter != counters_.begin()->first &&
        ImGui::GetItemRectMax().x + gap + looks::OptionWidth(name) <= right) {
      ImGui::SameLine(0.0f, gap);
    }
    if (looks::DrawOption(name, counter == picked_)) {
      picked_ = counter;
    }
  }
}

std::optional<protocol::Buy> MerchantWindow::BuildShelf(
    const protocol::Inventory& bag) const {
  const auto wares = counters_.find(picked_);
  if (wares == counters_.end()) {
    return std::nullopt;
  }
  std::optional<protocol::Buy> buy;
  // Each tab scrolls alone.
  ImGui::PushID(static_cast<int>(picked_));
  {
    Shelf shelf(static_cast<int>(wares->second.size()), 2, LargestCounter());
    for (const npcs::Ware& ware : wares->second) {
      const auto item = items_.by_id.find(ware.item());
      if (item == items_.by_id.end()) {
        continue;
      }
      ImGui::PushID(static_cast<int>(ware.item()));
      items::Stack stack;
      stack.set_item(ware.item());
      stack.set_count(std::min(amount_, StackSize(item->second)));
      const uint64_t cost = uint64_t{ware.price()} * stack.count();
      shelf.Next();
      StackSlot(items_, &stack, Shelf::picture());
      std::vector<std::string> facts = ItemLines(items_, stack);
      facts.erase(facts.begin());
      shelf.Describe(nanommo::NameOf(item->second), absl::StrJoin(facts, ", "));
      const bool enough = bag.gold() >= cost;
      const bool fits = Inventory(bag).Add(items_, stack) == 0;
      shelf.Price(GoldText(cost), enough);
      if (shelf.Button("Buy", enough && fits)) {
        buy.emplace();
        buy->set_npc(npc());
        buy->set_item(ware.item());
        buy->set_count(stack.count());
      }
      if (!(enough && fits) &&
          ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        Tooltip(enough ? Tr("Your bag is full. Make room for it first.")
                       : Tr("You haven't that many aurei."));
      }
      ImGui::PopID();
    }
  }
  ImGui::PopID();
  return buy;
}

void MerchantWindow::BuildPurse(uint32_t gold) {
  looks::DrawCoin();
  ImGui::TextUnformatted(GoldText(gold).c_str());
  const auto wares = counters_.find(picked_);
  if (wares == counters_.end() ||
      std::ranges::none_of(wares->second, [&](const npcs::Ware& ware) {
        const auto item = items_.by_id.find(ware.item());
        return item != items_.by_id.end() && StackSize(item->second) > 1;
      })) {
    return;
  }
  ImGui::SameLine(0.0f, Ui(28.0f));
  ImGui::TextUnformatted(Tr("Amount"));
  for (const uint32_t amount : kAmounts) {
    ImGui::SameLine(0.0f, Ui(8.0f));
    if (looks::DrawOption(absl::StrCat(amount).c_str(), amount == amount_)) {
      amount_ = amount;
    }
  }
}

std::optional<protocol::Buy> MerchantWindow::Build(
    const Company& company, const protocol::Inventory& bag) {
  if (!npc_) {
    return std::nullopt;
  }
  if (WalkedAway(company, *npc_)) {
    npc_.reset();
    return std::nullopt;
  }
  bool open = true;
  BeginMeeting(company, *npc_, name_, ShelfWidth(LargestCounter()), &open);
  SpokenText(Tr("Take your time, and tell me what you like."));
  ImGui::Separator();
  if (counters_.size() > 1) {
    BuildTabs();
    ImGui::Dummy({0.0f, Ui(2.0f)});
  }
  const std::optional<protocol::Buy> buy = BuildShelf(bag);
  ImGui::Separator();
  BuildPurse(bag.gold());
  EndPanel();
  if (!open) {
    npc_.reset();
  }
  return buy;
}

}  // namespace nanommo
