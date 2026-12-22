#include "client/ui/bag_window.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/figures/item_previews.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/ui/icon.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/look.h"
#include "client/ui/looks/modern.h"
#include "client/ui/looks/pages.h"
#include "client/ui/safe_area.h"
#include "client/ui/theme.h"
#include "common/protocol/places.h"
#include "server/world/inventory.h"

namespace nanommo {

namespace {

constexpr char kPayload[] = "ITEM";
// In points, at a scale of one.
constexpr float kBagSlot = 52.0f;
// In points over the screen's foot, clear of the corner's buttons, and of the
// woodcut's hotbar, which is wider.
constexpr float kOverButtons = 84.0f;
constexpr float kOverCut = 52.0f;

// Down the first column, and then the second.
constexpr std::size_t kWornRows = 5;
constexpr std::array<items::Slot, 9> kWornSlots = {
    items::SLOT_HEAD,     items::SLOT_BACK, items::SLOT_BODY,
    items::SLOT_LEGS,     items::SLOT_FEET, items::SLOT_MAIN_HAND,
    items::SLOT_OFF_HAND, items::SLOT_PET,  items::SLOT_MOUNT};

constexpr float kPictureMargin = 5.0f;
constexpr int kColumns = 6;
// As wide as both columns of what's worn and the six of the bag.
constexpr float kSheetWide = 8.0f * kBagSlot + 6.0f * 5.0f + 20.0f;
constexpr float kHoverPreview = 96.0f;
// Font Awesome's circle-question.
constexpr uint32_t kUnknownIcon = 0xF059;

// ImGui copies a payload byte for byte, which rules out the Place message.
struct Dragged {
  bool worn = false;
  uint32_t slot = 0;
  ImVec2 grab;
};

std::optional<Dragged> Held() {
  const ImGuiPayload* payload = ImGui::GetDragDropPayload();
  if (payload == nullptr || !payload->IsDataType(kPayload)) {
    return std::nullopt;
  }
  Dragged dragged;
  std::memcpy(&dragged, payload->Data, sizeof(dragged));
  return dragged;
}

protocol::Place PlaceOf(const Dragged& dragged) {
  return dragged.worn ? Worn(static_cast<items::Slot>(dragged.slot))
                      : InBag(dragged.slot);
}

uint32_t Key(const protocol::Place& place) {
  return place.has_bag() ? place.bag() : static_cast<uint32_t>(place.worn());
}

bool SamePlace(const protocol::Place& a, const protocol::Place& b) {
  return a.where_case() == b.where_case() && Key(a) == Key(b);
}

const items::Stack* StackAt(const protocol::Inventory& bag,
                            const protocol::Place& place) {
  const auto& slots = place.has_bag() ? bag.bag() : bag.worn();
  const auto found = slots.find(Key(place));
  return found != slots.end() ? &found->second : nullptr;
}

const items::Item* Find(const ItemTable& items, uint32_t id) {
  const auto found = items.by_id.find(id);
  return found != items.by_id.end() ? &found->second : nullptr;
}

std::string GoldLine(const protocol::Inventory& bag) {
  return absl::Substitute(TrN("$0 gold", "$0 gold", bag.gold()), bag.gold());
}

std::string Added(const items::Modifier& modifier) {
  return absl::StrCat(modifier.amount() >= 0 ? "+" : "", modifier.amount(), " ",
                      StatName(modifier.stat()));
}

uint32_t SlotIcon(items::Slot slot) {
  switch (slot) {
    case items::SLOT_MAIN_HAND:
      return 0xF6DE;  // hand-fist
    case items::SLOT_OFF_HAND:
      return 0xF132;  // shield
    case items::SLOT_HEAD:
      return 0xF8C0;  // hat-cowboy
    case items::SLOT_BODY:
      return 0xF553;  // shirt
    case items::SLOT_LEGS:
      return 0xF554;  // person-walking
    case items::SLOT_FEET:
      return 0xF696;  // socks
    case items::SLOT_PET:
      return 0xF1B0;  // paw
    case items::SLOT_BACK:
      return 0xE085;
    case items::SLOT_MOUNT:
      return 0xF6F0;
    default:
      return kUnknownIcon;
  }
}

std::string_view SlotDrawing(items::Slot slot) {
  switch (slot) {
    case items::SLOT_MAIN_HAND:
      return "sword";
    case items::SLOT_OFF_HAND:
      return "buckler";
    case items::SLOT_HEAD:
      return "cap";
    case items::SLOT_BODY:
      return "tunic";
    case items::SLOT_LEGS:
      return "trousers";
    case items::SLOT_FEET:
      return "boots";
    case items::SLOT_BACK:
      return "cloak";
    case items::SLOT_MOUNT:
      return "horse";
    default:
      return "";
  }
}

void DrawEmptyWorn(ImDrawList* draw, ImVec2 min, ImVec2 max, items::Slot slot) {
  if (const std::string_view drawing = SlotDrawing(slot);
      looks::Drawn() && !drawing.empty()) {
    looks::DrawWanting(draw, min, max, drawing);
    return;
  }
  DrawSlotIcon(draw, min, max, Icon(SlotIcon(slot)).c_str(), colors::kMuted,
               0.3f);
}

void DrawPreview(ImDrawList* draw, ImVec2 min, ImVec2 max, Texture2D preview,
                 float alpha = 1.0f) {
  if (looks::Drawn()) {
    return looks::DrawItem(draw, min, max, preview, alpha);
  }
  const float margin = Ui(kPictureMargin);
  min = {min.x + margin, min.y + margin};
  max = {max.x - margin, max.y - margin};
  draw->AddImage(static_cast<ImTextureID>(preview.id), min, max, {0.0f, 1.0f},
                 {1.0f, 0.0f}, Faded(IM_COL32_WHITE, alpha));
}

void ItemTooltip(uint32_t item, std::vector<std::string> lines,
                 const char* last = nullptr) {
  const std::optional<Texture2D> preview = ItemPreviews::Turning(item);
  if (last != nullptr) {
    lines.emplace_back(last);
  }
  const std::string title = lines.front();
  lines.erase(lines.begin());
  ImTextureID picture = 0;
  if (preview) {
    picture = looks::Drawn() ? looks::PrintItem(*preview, true)
                             : static_cast<ImTextureID>(preview->id);
  }
  CentredTooltip(title, lines, picture, Ui(kHoverPreview));
}

void DrawItemPlace(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 edge,
                   bool empty) {
  if (looks::Drawn()) {
    looks::DrawPlace(draw, min, max, edge, empty);
  } else {
    DrawSlot(draw, min, max, edge);
  }
}

void DrawItemCount(ImDrawList* draw, ImVec2 max, uint32_t count) {
  if (looks::Drawn()) {
    return looks::DrawCount(draw, max, count);
  }
  const std::string text = absl::StrCat(count);
  ImFont* bold = GetFonts().bold;
  const float size = Ui(14.0f);
  const ImVec2 extent = bold->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str());
  DrawShadowedText(draw, bold, size,
                   {max.x - extent.x - Ui(4.0f), max.y - extent.y - Ui(2.0f)},
                   colors::kPaper, text.c_str());
}

protocol::ItemAction MoveTo(const protocol::Place& from,
                            const protocol::Place& to, uint32_t count = 0) {
  protocol::ItemAction action;
  *action.mutable_move()->mutable_from() = from;
  *action.mutable_move()->mutable_to() = to;
  action.mutable_move()->set_count(count);
  return action;
}

protocol::Place WornPlace(const items::Item& item,
                          const protocol::Inventory& bag) {
  const bool second = item.has_weapon() &&
                      bag.worn().contains(items::SLOT_MAIN_HAND) &&
                      !bag.worn().contains(items::SLOT_OFF_HAND);
  return Worn(second ? items::SLOT_OFF_HAND : item.equip().slot());
}

bool Fits(const ItemTable& items, const protocol::Inventory& bag,
          const protocol::Place& from, const protocol::Place& to) {
  Inventory copy(bag);
  return copy.Move(items, from, to).ok();
}

}  // namespace

const char* StatName(items::Stat stat) {
  switch (stat) {
    case items::STAT_DAMAGE:
      return Tr("damage");
    case items::STAT_HEALTH:
      return Tr("health");
    case items::STAT_ARMOUR:
      return Tr("armour");
    default:
      return Tr("nothing");
  }
}

uint32_t TintOf(const items::Item* item) {
  if (item == nullptr || !item->look().has_tint()) {
    return colors::kPaper;
  }
  // 0xRRGGBBAA in the file.
  const uint32_t rgba = item->look().tint();
  return IM_COL32((rgba >> 24) & 0xFF, (rgba >> 16) & 0xFF, (rgba >> 8) & 0xFF,
                  rgba & 0xFF);
}

std::vector<std::string> ItemLines(const ItemTable& items,
                                   const items::Stack& stack) {
  const items::Item* item = Find(items, stack.item());
  if (item == nullptr) {
    return {Tr("An item this client doesn't know")};
  }
  std::vector<std::string> lines = {NameOf(*item)};
  for (const items::Modifier& modifier : item->equip().modifiers()) {
    lines.push_back(Added(modifier));
  }
  for (const items::Modifier& roll : stack.rolls()) {
    lines.push_back(absl::Substitute(Tr("$0, rolled"), Added(roll)));
  }
  if (item->has_use()) {
    const items::Use& use = item->use();
    if (use.heal() > 0) {
      lines.push_back(use.cooldown_ms() > 0
                          ? absl::Substitute(Tr("Heals $0, one every $1 s"),
                                             use.heal(),
                                             use.cooldown_ms() / 1000)
                          : absl::Substitute(Tr("Heals $0"), use.heal()));
    }
    for (const items::Modifier& modifier : use.modifiers()) {
      lines.push_back(use.cooldown_ms() > 0
                          ? absl::Substitute(Tr("$0 for $1 s, one every $2 s"),
                                             Added(modifier),
                                             use.lasts_ms() / 1000,
                                             use.cooldown_ms() / 1000)
                          : absl::Substitute(Tr("$0 for $1 s"), Added(modifier),
                                             use.lasts_ms() / 1000));
    }
  }
  return lines;
}

void StackTooltip(const ItemTable& items, const items::Stack& stack) {
  ItemTooltip(stack.item(), ItemLines(items, stack));
}

std::optional<uint32_t> FirstEmptySlot(const protocol::Inventory& bag) {
  for (uint32_t slot = 0; slot < kBagSlots; ++slot) {
    if (!bag.bag().contains(slot)) {
      return slot;
    }
  }
  return std::nullopt;
}

std::optional<protocol::ItemAction> QuickAction(const ItemTable& items,
                                                const protocol::Inventory& bag,
                                                const protocol::Place& place) {
  const items::Stack* stack = StackAt(bag, place);
  const items::Item* item =
      stack != nullptr ? Find(items, stack->item()) : nullptr;
  if (item == nullptr) {
    return std::nullopt;
  }
  if (place.has_worn()) {
    if (const std::optional<uint32_t> empty = FirstEmptySlot(bag)) {
      return MoveTo(place, InBag(*empty));
    }
    return std::nullopt;
  }
  if (item->has_use()) {
    protocol::ItemAction action;
    action.set_use(place.bag());
    return action;
  }
  if (item->has_equip()) {
    return MoveTo(place, WornPlace(*item, bag));
  }
  return std::nullopt;
}

std::optional<protocol::ItemAction> ItemSlot(
    const ItemTable& items, const protocol::Inventory& bag,
    const protocol::Place& place, float size, bool locked,
    std::optional<items::Stack>* linked,
    std::optional<protocol::Place>* front) {
  const items::Stack* stack = StackAt(bag, place);
  const items::Item* item =
      stack != nullptr ? Find(items, stack->item()) : nullptr;
  std::optional<protocol::ItemAction> action;
  ImGui::PushID(place.has_bag() ? static_cast<int>(place.bag())
                                : 100 + static_cast<int>(place.worn()));

  const bool clicked = ImGui::InvisibleButton("##slot", {size, size});
  const bool hovered = ImGui::IsItemHovered();
  const ImVec2 min = ImGui::GetItemRectMin();
  const ImVec2 max = ImGui::GetItemRectMax();

  if (stack != nullptr && !locked &&
      ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
    const ImVec2 down = ImGui::GetIO().MouseClickedPos[ImGuiMouseButton_Left];
    const Dragged dragged{.worn = place.has_worn(),
                          .slot = Key(place),
                          .grab = {down.x - min.x, down.y - min.y}};
    ImGui::SetDragDropPayload(kPayload, &dragged, sizeof(dragged),
                              ImGuiCond_Once);
    ImGui::EndDragDropSource();
  }
  const std::optional<Dragged> held = Held();
  const bool source = held && SamePlace(PlaceOf(*held), place);

  ImU32 edge = 0;
  if (held && !source && ImGui::BeginDragDropTarget()) {
    const protocol::Place from = PlaceOf(*held);
    const bool fits = !locked && Fits(items, bag, from, place);
    edge = fits ? colors::kGood : colors::kHealth;
    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(
            kPayload, ImGuiDragDropFlags_AcceptBeforeDelivery |
                          ImGuiDragDropFlags_AcceptNoDrawDefaultRect);
        payload != nullptr && payload->IsDelivery() && fits) {
      const items::Stack* moving = StackAt(bag, from);
      const uint32_t count =
          ImGui::GetIO().KeyShift && moving != nullptr && moving->count() > 1
              ? moving->count() / 2
              : 0;
      action = MoveTo(from, place, count);
    }
    ImGui::EndDragDropTarget();
  } else if ((hovered && !held) || (front != nullptr && *front && !held &&
                                    SamePlace(**front, place))) {
    edge = colors::kGold;
  }

  ImDrawList* draw = ImGui::GetWindowDrawList();
  DrawItemPlace(draw, min, max, edge, stack == nullptr && place.has_bag());
  // Round the held item, which covers the slot under it.
  if (held && !source && edge != 0) {
    const float out = Ui(3.0f);
    draw->AddRect({min.x - out, min.y - out}, {max.x + out, max.y + out}, edge,
                  Ui(2.0f), 0, Ui(2.0f));
  }
  if (stack != nullptr) {
    const ImU32 tint = TintOf(item);
    const std::optional<Texture2D> preview = ItemPreviews::Of(stack->item());
    const std::string icon =
        preview ? ""
                : Icon(item != nullptr ? item->look().icon() : kUnknownIcon);
    const float alpha = source ? 0.25f : locked ? 0.45f : 1.0f;
    DrawSlotIcon(draw, min, max, icon.c_str(), tint, alpha);
    if (preview) {
      DrawPreview(draw, min, max, *preview, alpha);
    }
    if (stack->count() > 1 && !source) {
      DrawItemCount(draw, max, stack->count());
    }
    if (source) {
      DrawDragged(icon.c_str(), tint, size, held->grab);
      if (preview) {
        const ImVec2 mouse = ImGui::GetMousePos();
        const ImVec2 corner{mouse.x - held->grab.x, mouse.y - held->grab.y};
        DrawPreview(ImGui::GetForegroundDrawList(), corner,
                    {corner.x + size, corner.y + size}, *preview);
      }
    }
  } else if (place.has_worn()) {
    DrawEmptyWorn(draw, min, max, place.worn());
  }

  if (stack != nullptr && !locked && hovered &&
      ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
    action = QuickAction(items, bag, place);
  }
  if (linked != nullptr && stack != nullptr && !locked && clicked &&
      ImGui::GetIO().KeyShift) {
    *linked = *stack;
  }
  if (hovered && !held && front != nullptr && stack != nullptr) {
    *front = place;
  } else if (hovered && !held && !ImGui::IsPopupOpen("menu")) {
    if (stack == nullptr) {
      ImGui::BeginTooltip();
      ImGui::TextDisabled(
          "%s", place.has_worn() ? NameOf(place.worn()) : Tr("Empty"));
      ImGui::EndTooltip();
    } else {
      ItemTooltip(stack->item(), ItemLines(items, *stack),
                  locked ? Tr("Offered in the trade") : nullptr);
    }
  }

  if (stack != nullptr && !locked && ImGui::BeginPopupContextItem("menu")) {
    if (place.has_bag() && item != nullptr && item->has_use() &&
        ImGui::MenuItem(TrLabel("Use"))) {
      action.emplace().set_use(place.bag());
    }
    if (place.has_bag() && item != nullptr && item->has_equip() &&
        ImGui::MenuItem(TrLabel("Wear"))) {
      action = MoveTo(place, WornPlace(*item, bag));
    }
    const std::optional<uint32_t> empty = FirstEmptySlot(bag);
    if (place.has_worn() &&
        ImGui::MenuItem(TrLabel("Take off"), nullptr, false,
                        empty.has_value()) &&
        empty) {
      action = MoveTo(place, InBag(*empty));
    }
    if (place.has_bag() && stack->count() > 1 &&
        ImGui::MenuItem(TrLabel("Split"), nullptr, false, empty.has_value()) &&
        empty) {
      action = MoveTo(place, InBag(*empty), stack->count() / 2);
    }
    if (ImGui::MenuItem(TrLabel("Drop"))) {
      *action.emplace().mutable_drop() = place;
    }
    ImGui::EndPopup();
  }
  ImGui::PopID();
  return action;
}

bool StackSlot(const ItemTable& items, const items::Stack* stack, float size,
               uint32_t edge) {
  const bool clicked = ImGui::InvisibleButton("##stack", {size, size});
  const ImVec2 min = ImGui::GetItemRectMin();
  const ImVec2 max = ImGui::GetItemRectMax();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  DrawItemPlace(draw, min, max, edge, stack == nullptr);
  if (stack == nullptr) {
    return false;
  }
  const items::Item* item = Find(items, stack->item());
  const std::optional<Texture2D> preview = ItemPreviews::Of(stack->item());
  DrawSlotIcon(
      draw, min, max,
      preview
          ? ""
          : Icon(item != nullptr ? item->look().icon() : kUnknownIcon).c_str(),
      TintOf(item));
  if (preview) {
    DrawPreview(draw, min, max, *preview);
  }
  if (stack->count() > 1) {
    DrawItemCount(draw, max, stack->count());
  }
  if (ImGui::IsItemHovered()) {
    ItemTooltip(stack->item(), ItemLines(items, *stack));
  }
  return clicked;
}

std::optional<protocol::Place> AcceptItem() {
  const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kPayload);
  if (payload == nullptr) {
    return std::nullopt;
  }
  Dragged dragged;
  std::memcpy(&dragged, payload->Data, sizeof(dragged));
  return PlaceOf(dragged);
}

std::optional<protocol::ItemAction> BagWindow::Build(
    const protocol::Inventory& bag, const protocol::TradeSide& offered) {
  std::optional<protocol::ItemAction> action;
  if (const std::optional<Dragged> held = Held();
      held && ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
      !ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow |
                              ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
    throwing_ = PlaceOf(*held);
  }
  if (throwing_) {
    if (std::optional<protocol::ItemAction> done = BuildThrowAway(bag)) {
      action = std::move(done);
    }
  }
  if (!visible_) {
    return action;
  }
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  const bool cut = looks::Drawn();
  if (TouchScreen()) {
    ImGui::SetNextWindowPos(
        {display.x - ScreenSafeArea().right - Ui(18.0f), display.y * 0.55f},
        ImGuiCond_FirstUseEver, {1.0f, 0.5f});
  } else {
    ImGui::SetNextWindowPos({display.x - Ui(cut ? 26.0f : 18.0f),
                             display.y - Ui(cut ? kOverCut : kOverButtons)},
                            ImGuiCond_FirstUseEver, {1.0f, 1.0f});
  }
  const auto begin = [&](const char* name, ImGuiWindowFlags flags) {
    return cut ? BeginSheet(name, &visible_, flags)
               : BeginPanel(name, &visible_, flags);
  };
  if (begin("Bag", ImGuiWindowFlags_AlwaysAutoResize |
                       ImGuiWindowFlags_NoSavedSettings)) {
    const float slot = Ui(kBagSlot);
    if (cut) {
      action = BuildWorn(bag, slot);
    }
    ImGui::BeginGroup();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, Ui(ImVec2{5.0f, 5.0f}));
    for (uint32_t index = 0; index < kBagSlots; ++index) {
      if (index % kColumns != 0) {
        ImGui::SameLine();
      }
      if (std::optional<protocol::ItemAction> done =
              ItemSlot(items_, bag, InBag(index), slot,
                       offered.bag().contains(index), &link_, &front_)) {
        action = std::move(done);
      }
    }
    ImGui::PopStyleVar();
    ImGui::EndGroup();
    if (cut) {
      BuildFront(bag, offered);
    } else {
      ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(colors::kGold),
                         ICON_FA_COINS " %s", GoldLine(bag).c_str());
    }
  }
  EndPanel();
  return action;
}

void BagWindow::BuildFront(const protocol::Inventory& bag,
                           const protocol::TradeSide& offered) {
  if (!front_ || StackAt(bag, *front_) == nullptr) {
    front_.reset();
    for (uint32_t index = 0; index < kBagSlots && !front_; ++index) {
      if (bag.bag().contains(index)) {
        front_ = InBag(index);
      }
    }
  }
  const float tall = Ui(108.0f);
  const float wide = Ui(kSheetWide);
  const ImVec2 min = ImGui::GetCursorScreenPos();
  const ImVec2 max{min.x + wide, min.y + tall};
  ImGui::Dummy({wide, tall});
  ImDrawList* draw = ImGui::GetWindowDrawList();
  looks::Block(draw, min, max, 570);
  const items::Stack* stack = front_ ? StackAt(bag, *front_) : nullptr;
  if (stack == nullptr) {
    return;
  }
  const float side = tall - Ui(12.0f);
  const ImVec2 at{min.x + Ui(10.0f), min.y + Ui(6.0f)};
  if (const std::optional<Texture2D> preview =
          ItemPreviews::Turning(stack->item())) {
    looks::Block(draw, at, {at.x + side, at.y + side}, 571, looks::kSheet);
    draw->AddImage(looks::PrintItem(*preview, true), at,
                   {at.x + side, at.y + side}, {0.0f, 1.0f}, {1.0f, 0.0f});
  }
  std::vector<std::string> lines = ItemLines(items_, *stack);
  if (const items::Item* item = Find(items_, stack->item());
      item != nullptr && item->has_equip()) {
    lines.insert(lines.begin() + 1, NameOf(item->equip().slot()));
  }
  if (front_->has_bag() && offered.bag().contains(front_->bag())) {
    lines.emplace_back(Tr("Offered in the trade"));
  }
  const float left = at.x + side + Ui(14.0f);
  const float room = max.x - left - Ui(12.0f);
  float y = min.y + Ui(8.0f);
  y += looks::Say(draw, GetFonts().title, Ui(29.0f), {left, y}, looks::kBone,
                  lines.front(), room);
  for (std::size_t i = 1; i < lines.size() && y < max.y - Ui(18.0f); ++i) {
    y += looks::Say(draw, GetFonts().text, Ui(16.0f), {left, y}, looks::kAsh,
                    lines[i], room) +
         Ui(2.0f);
  }
}

std::optional<protocol::ItemAction> BagWindow::BuildWorn(
    const protocol::Inventory& bag, float slot) {
  std::optional<protocol::ItemAction> action;
  const float gap = Ui(5.0f);
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  for (std::size_t i = 0; i < kWornSlots.size(); ++i) {
    const auto column = static_cast<float>(i / kWornRows);
    const auto row = static_cast<float>(i % kWornRows);
    ImGui::SetCursorScreenPos(
        {origin.x + column * (slot + gap), origin.y + row * (slot + gap)});
    if (std::optional<protocol::ItemAction> done = ItemSlot(
            items_, bag, Worn(kWornSlots[i]), slot, false, &link_, &front_)) {
      action = std::move(done);
    }
  }
  const float wide = 2.0f * slot + gap;
  const float foot = origin.y + static_cast<float>(kWornRows) * (slot + gap);
  ImGui::SetCursorScreenPos({origin.x, foot});
  ImGui::Dummy({wide, slot});
  looks::DrawGold(draw, {origin.x, foot}, wide, slot, bag.gold());
  if (ImGui::IsItemHovered()) {
    ImGui::SetTooltip("%s", GoldLine(bag).c_str());
  }
  looks::Plumb(draw, {origin.x + wide + Ui(10.0f), origin.y},
               foot + slot - origin.y);
  ImGui::SetCursorScreenPos({origin.x + wide + Ui(20.0f), origin.y});
  return action;
}

std::optional<protocol::ItemAction> BagWindow::BuildThrowAway(
    const protocol::Inventory& bag) {
  if (!throwing_) {
    return std::nullopt;
  }
  const protocol::Place place = *throwing_;
  const items::Stack* stack = StackAt(bag, place);
  const items::Item* item =
      stack != nullptr ? Find(items_, stack->item()) : nullptr;
  if (stack == nullptr) {
    throwing_.reset();
    return std::nullopt;
  }
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x / 2.0f, display.y * 0.42f},
                          ImGuiCond_Always, {0.5f, 0.5f});
  bool open = true;
  std::optional<protocol::ItemAction> action;
  BeginPanel("Drop?", &open,
             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoSavedSettings);
  const char* name = item != nullptr ? NameOf(*item) : Tr("this item");
  ImGui::TextUnformatted(
      absl::Substitute(
          TrN("Drop the $1 on the ground?",
              "Drop all $0 of the $1 on the ground?", CountOf(*stack)),
          CountOf(*stack), name)
          .c_str());
  ImGui::Spacing();
  if (GameButton("Drop", Ui(150.0f), true)) {
    *action.emplace().mutable_drop() = place;
    open = false;
  }
  ImGui::SameLine();
  if (GameButton("Keep it", Ui(150.0f)) ||
      ImGui::IsKeyPressed(ImGuiKey_Escape)) {
    open = false;
  }
  EndPanel();
  if (!open) {
    throwing_.reset();
  }
  return action;
}

}  // namespace nanommo
