#include "client/ui/bag_window.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/platform/input.h"
#include "client/ui/control.h"
#include "client/ui/gear_change.h"
#include "client/ui/icon.h"
#include "client/ui/item_previews.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/pages.h"
#include "client/ui/looks/palette.h"
#include "client/ui/pop_menu.h"
#include "client/ui/safe_area.h"
#include "client/ui/theme.h"
#include "client/ui/told.h"
#include "common/content/resources.h"
#include "common/protocol/places.h"
#include "server/world/inventory.h"

namespace nanommo {

namespace {

constexpr char kPayload[] = "ITEM";
constexpr float kBagSlot = 52.0f;
constexpr float kFoot = 52.0f;
constexpr float kFootText = 16.0f;

// First column top to bottom, then the second.
constexpr std::size_t kWornRows = 5;
constexpr std::array<items::Slot, 9> kWornSlots = {
    items::SLOT_HEAD,     items::SLOT_BACK, items::SLOT_BODY,
    items::SLOT_LEGS,     items::SLOT_FEET, items::SLOT_MAIN_HAND,
    items::SLOT_OFF_HAND, items::SLOT_PET,  items::SLOT_MOUNT};

constexpr int kColumns = 6;
constexpr float kSheetWide = 8.0f * kBagSlot + 6.0f * 5.0f + 20.0f;
constexpr float kHoverPreview = 96.0f;

// Trivially copyable, since ImGui copies payloads with memcpy.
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
  return absl::Substitute(TrN("$0 aureus", "$0 aurei", bag.gold()), bag.gold());
}

std::string Added(const items::Modifier& modifier) {
  const bool percent = modifier.stat() == items::STAT_CRITICAL ||
                       modifier.stat() == items::STAT_ACCURACY ||
                       modifier.stat() == items::STAT_DODGE;
  return absl::StrCat(modifier.amount() >= 0 ? "+" : "", modifier.amount(),
                      percent ? "% " : " ", StatName(modifier.stat()));
}

/// Whether the lines of an item say the same as the changes, as they do for one
/// that goes into an empty slot.
bool AlreadySaid(std::span<const GearChange> changes,
                 const std::vector<std::string>& lines) {
  return lines.size() == changes.size() + 1 &&
         std::ranges::all_of(changes, [&lines](const GearChange& change) {
           return std::ranges::contains(lines, change.words);
         });
}

ImU32 ColorOf(const GearChange& change) {
  return change.better ? looks::kHealed : looks::kVermilion;
}

void ItemTooltip(uint32_t item, std::vector<std::string> lines,
                 const char* last = nullptr,
                 std::span<const GearChange> changes = {}) {
  const std::optional<Texture2D> preview = ItemPreviews::Of(item);
  if (AlreadySaid(changes, lines)) {
    changes = {};
  }
  if (last != nullptr) {
    lines.emplace_back(last);
  }
  const std::string title = lines.front();
  lines.erase(lines.begin());
  std::vector<TintedLine> below;
  if (!changes.empty()) {
    below.push_back({.words = Tr("Once worn"), .color = looks::kDust});
  }
  for (const GearChange& change : changes) {
    below.push_back({.words = change.words, .color = ColorOf(change)});
  }
  CentredTooltip(title, lines,
                 preview ? static_cast<ImTextureID>(preview->id) : 0,
                 Ui(kHoverPreview), below);
}

protocol::ItemAction MoveTo(const protocol::Place& from,
                            const protocol::Place& to, uint32_t count = 0) {
  protocol::ItemAction action;
  *action.mutable_move()->mutable_from() = from;
  *action.mutable_move()->mutable_to() = to;
  action.mutable_move()->set_count(count);
  return action;
}

/// The first three changes at the right of the foot. Returns the width that
/// they take from the other lines.
float DrawChanges(ImDrawList* draw, ImVec2 top_right,
                  std::span<const GearChange> changes) {
  constexpr std::size_t kRoom = 3;
  ImFont* font = GetFonts().text;
  const float size = Ui(kFootText);
  float wide = 0.0f;
  for (const GearChange& change :
       changes.first(std::min(changes.size(), kRoom))) {
    wide = std::max(wide, looks::Extent(font, size, change.words).x);
    looks::SayRight(draw, font, size, top_right, ColorOf(change), change.words);
    top_right.y += looks::Extent(font, size, change.words).y + Ui(2.0f);
  }
  return wide > 0.0f ? wide + Ui(14.0f) : 0.0f;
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
      return Tr("armor");
    case items::STAT_CRITICAL:
      return Tr("chance of a critical hit");
    case items::STAT_ACCURACY:
      return Tr("accuracy");
    case items::STAT_DODGE:
      return Tr("dodge");
    default:
      return Tr("nothing");
  }
}

std::vector<std::string> ItemLines(const ItemTable& items,
                                   const items::Stack& stack) {
  const items::Item* item = Find(items, stack.item());
  if (item == nullptr) {
    return {Tr("An item this client doesn't know")};
  }
  std::vector<std::string> lines = {NameOf(*item)};
  if (item->has_weapon()) {
    const items::Weapon& weapon = item->weapon();
    lines.push_back(absl::Substitute(
        Tr("$0 damage every $1 s, $2 m reach"), weapon.damage(),
        static_cast<float>(weapon.swing_ms()) / 1000.0f, weapon.reach()));
  }
  for (const items::Modifier& modifier : item->equip().modifiers()) {
    lines.push_back(Added(modifier));
  }
  for (const items::Modifier& roll : stack.rolls()) {
    if (roll.amount() != 0) {
      lines.push_back(absl::Substitute(Tr("$0, rolled"), Added(roll)));
    }
  }
  if (item->equip().two_handed()) {
    lines.emplace_back(Tr("Takes both hands"));
  }
  if (const float speed = SpeedOf(*item); speed != 1.0f) {
    lines.push_back(absl::Substitute(Tr("Harvests $0% faster"),
                                     std::lround(100.0f * (speed - 1.0f))));
  }
  if (item->has_rod()) {
    lines.push_back(
        absl::Substitute(Tr("Casts up to $0 m"), item->rod().reach()));
  }
  if (item->has_rod() || item->has_tool()) {
    lines.emplace_back(Tr("Works from the bag"));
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

std::vector<std::string> FootLines(const ItemTable& items,
                                   const items::Stack& stack, bool offered) {
  constexpr std::size_t kRoom = 3;
  std::vector<std::string> lines = ItemLines(items, stack);
  if (offered) {
    lines.emplace_back(Tr("Offered in the trade"));
  }
  const items::Item* item = Find(items, stack.item());
  if (item != nullptr && item->has_equip() && lines.size() <= kRoom) {
    lines.insert(lines.begin() + 1, NameOf(item->equip().slot()));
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
    return MoveTo(place, WornPlace(items, *item, bag));
  }
  return std::nullopt;
}

namespace {

/// What the right button offers on an item, in the popup "menu".
std::optional<protocol::ItemAction> ItemMenu(const ItemTable& items,
                                             const protocol::Inventory& bag,
                                             const protocol::Place& place,
                                             const items::Stack& stack) {
  PopMenu menu("menu");
  if (!menu) {
    return std::nullopt;
  }
  std::optional<protocol::ItemAction> action;
  const items::Item* item = Find(items, stack.item());
  const std::optional<uint32_t> empty = FirstEmptySlot(bag);
  if (item != nullptr) {
    menu.Title(NameOf(*item));
  }
  if (place.has_bag() && item != nullptr && item->has_use() &&
      menu.Line("potion", Tr("Use"))) {
    action.emplace().set_use(place.bag());
  }
  if (place.has_bag() && item != nullptr && item->has_equip() &&
      menu.Line("tunic", Tr("Wear"))) {
    action = MoveTo(place, WornPlace(items, *item, bag));
  }
  if (place.has_worn() && menu.Line("bag", Tr("Take off"), empty.has_value()) &&
      empty) {
    action = MoveTo(place, InBag(*empty));
  }
  if (place.has_bag() && stack.count() > 1 &&
      menu.Line("", Tr("Split"), empty.has_value()) && empty) {
    action = MoveTo(place, InBag(*empty), stack.count() / 2);
  }
  if (menu.Line("", Tr("Drop"))) {
    *action.emplace().mutable_drop() = place;
  }
  return action;
}

}  // namespace

std::optional<protocol::ItemAction> ItemSlot(
    const ItemTable& items, const protocol::Inventory& bag,
    const protocol::Place& place, float size, bool locked,
    std::optional<items::Stack>* linked, std::optional<protocol::Place>* front,
    std::span<const GearChange> changes) {
  const items::Stack* stack = StackAt(bag, place);
  std::optional<protocol::ItemAction> action;
  ImGui::PushID(place.has_bag() ? static_cast<int>(place.bag())
                                : 100 + static_cast<int>(place.worn()));

  const bool clicked = Control("##slot", {size, size});
  if (stack == nullptr) {
    TellAbout(place.has_worn() ? NameOf(place.worn()) : "");
    TellAbout(Tr("Empty"));
  } else if (front != nullptr && ImGui::IsItemFocused()) {
    for (const std::string& line : ItemLines(items, *stack)) {
      TellAbout(line);
    }
  }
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
  looks::DrawPlace(draw, min, max, edge, stack == nullptr);
  // Outlined around the dragged item, which covers the slot below.
  if (held && !source && edge != 0) {
    const float out = Ui(3.0f);
    draw->AddRect({min.x - out, min.y - out}, {max.x + out, max.y + out}, edge,
                  Ui(2.0f), 0, Ui(2.0f));
  }
  if (stack != nullptr) {
    looks::DrawItem(draw, min, max, stack->item(),
                    source   ? 0.25f
                    : locked ? 0.45f
                             : 1.0f,
                    source ? 1 : stack->count());
    if (AllBetter(changes) && !source && !locked) {
      looks::DrawBetter(draw, min, max);
    }
    if (source) {
      const ImVec2 mouse = ImGui::GetMousePos();
      const ImVec2 corner{mouse.x - held->grab.x, mouse.y - held->grab.y};
      looks::DrawItem(ImGui::GetForegroundDrawList(), corner,
                      {corner.x + size, corner.y + size}, stack->item());
    }
  } else if (const items::Item* both = TwoHanded(items, bag);
             both != nullptr && place.has_worn() &&
             place.worn() == items::SLOT_OFF_HAND) {
    looks::DrawItem(draw, min, max, both->id(), 0.3f);
  } else if (place.has_worn()) {
    looks::DrawWanting(draw, min, max, place.worn());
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
    if (stack == nullptr && place.has_worn()) {
      Tooltip(NameOf(place.worn()));
    } else if (stack != nullptr) {
      ItemTooltip(stack->item(), ItemLines(items, *stack),
                  locked ? Tr("Offered in the trade") : nullptr, changes);
    }
  }

  if (stack != nullptr && !locked) {
    if (clicked && Navigating()) {
      ImGui::OpenPopup("menu");
    }
    ImGui::OpenPopupOnItemClick("menu");
    if (std::optional<protocol::ItemAction> chosen =
            ItemMenu(items, bag, place, *stack)) {
      action = std::move(chosen);
    }
  }
  ImGui::PopID();
  return action;
}

bool StackSlot(const ItemTable& items, const items::Stack* stack, float size,
               uint32_t edge, std::span<const GearChange> changes) {
  const bool clicked = Control("##stack", {size, size});
  if (stack == nullptr) {
    TellAbout(Tr("Empty"));
  }
  const ImVec2 min = ImGui::GetItemRectMin();
  const ImVec2 max = ImGui::GetItemRectMax();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  looks::DrawPlace(draw, min, max, edge, stack == nullptr);
  if (stack == nullptr) {
    return false;
  }
  looks::DrawItem(draw, min, max, stack->item(), 1.0f, stack->count());
  if (AllBetter(changes)) {
    looks::DrawBetter(draw, min, max);
  }
  if (ImGui::IsItemHovered()) {
    ItemTooltip(stack->item(), ItemLines(items, *stack), nullptr, changes);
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
    const protocol::Inventory& bag, int level,
    const protocol::TradeSide& offered) {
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
  if (TouchScreen()) {
    ImGui::SetNextWindowPos(
        {display.x - ScreenSafeArea().right - Ui(18.0f), display.y * 0.55f},
        ImGuiCond_FirstUseEver, {1.0f, 0.5f});
  } else {
    ImGui::SetNextWindowPos({display.x - Ui(26.0f), display.y - Ui(kFoot)},
                            ImGuiCond_FirstUseEver, {1.0f, 1.0f});
  }
  if (BeginPanel("##Bag", &visible_,
                 ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoSavedSettings)) {
    TellWindow(Tr("Your bag"));
    const float slot = Ui(kBagSlot);
    action = BuildWorn(bag, slot);
    ImGui::BeginGroup();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, Ui(ImVec2{5.0f, 5.0f}));
    for (uint32_t index = 0; index < kBagSlots; ++index) {
      if (index % kColumns != 0) {
        ImGui::SameLine();
      }
      if (std::optional<protocol::ItemAction> done = ItemSlot(
              items_, bag, InBag(index), slot, offered.bag().contains(index),
              &link_, &front_, ChangesAt(bag, level, InBag(index)))) {
        action = std::move(done);
      }
    }
    ImGui::PopStyleVar();
    ImGui::EndGroup();
    BuildFront(bag, level, offered);
  }
  EndPanel();
  return action;
}

std::vector<GearChange> BagWindow::ChangesAt(
    const protocol::Inventory& bag, int level,
    const protocol::Place& place) const {
  const items::Stack* stack = place.has_bag() ? StackAt(bag, place) : nullptr;
  return stack != nullptr ? ChangesWith(content_, level, bag, *stack)
                          : std::vector<GearChange>();
}

void BagWindow::BuildFront(const protocol::Inventory& bag, int level,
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
  looks::Rule(draw, min.x, max.x, min.y + Ui(4.0f), 570);
  if (!front_) {
    return;
  }
  const items::Stack* stack = StackAt(bag, *front_);
  if (stack == nullptr) {
    return;
  }
  const float side = tall - Ui(16.0f);
  const ImVec2 at{min.x, min.y + Ui(16.0f)};
  looks::DrawItemTile(draw, at, {at.x + side, at.y + side}, stack->item());
  const std::vector<std::string> lines =
      FootLines(items_, *stack,
                front_->has_bag() && offered.bag().contains(front_->bag()));
  const float left = at.x + side + Ui(16.0f);
  const float room = max.x - left;
  float y = at.y;
  y += looks::Say(draw, GetFonts().title, Ui(29.0f), {left, y}, looks::kChalk,
                  lines.front(), room);
  const std::vector<GearChange> changes = ChangesAt(bag, level, *front_);
  const float beside = AlreadySaid(changes, ItemLines(items_, *stack))
                           ? 0.0f
                           : DrawChanges(draw, {max.x, y}, changes);
  for (std::size_t i = 1; i < lines.size() && y < max.y - Ui(18.0f); ++i) {
    y += looks::Say(draw, GetFonts().text, Ui(kFootText), {left, y},
                    looks::kAsh, lines[i], room - beside) +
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
    const std::size_t column = i / kWornRows;
    const std::size_t row = i % kWornRows;
    ImGui::SetCursorScreenPos(
        {origin.x + static_cast<float>(column) * (slot + gap),
         origin.y + static_cast<float>(row) * (slot + gap)});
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
    Tooltip(GoldLine(bag));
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
