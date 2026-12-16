#include "client/ui/hotbar.h"

#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/input.h"
#include "client/platform/touch.h"
#include "client/render/picking.h"
#include "client/ui/icon.h"
#include "client/ui/theme.h"
#include "extras/IconsFontAwesome6.h"

namespace nanommo {

namespace {

// In points, at a scale of one.
constexpr float kSlot = 54.0f;
constexpr float kGap = 6.0f;
constexpr float kPadding = 12.0f;

constexpr char kPayload[] = "SKILL";

// As most games show a skill without a target.
constexpr ImU32 kNoTarget = IM_COL32(242, 77, 64, 255);

// A skill's colour, which its icon's in: its first fx's, as it looks in the
// world, or else the paper of the words.
ImU32 SkillColor(const skills::Skill& skill) {
  for (const skills::Fx& fx : skill.look().fx()) {
    if (fx.color() != 0) {
      const uint32_t rgba = fx.color();
      return IM_COL32((rgba >> 24) & 0xFF, (rgba >> 16) & 0xFF,
                      (rgba >> 8) & 0xFF, 255);
    }
  }
  return colors::kPaper;
}

void DrawCentered(ImDrawList* draw, ImFont* font, ImVec2 at, float size,
                  ImU32 color, const std::string& text) {
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str());
  DrawShadowedText(draw, font, size, {at.x - extent.x / 2, at.y - extent.y / 2},
                   color, text.c_str());
}

// Shades the share of the slot that's still cooling down, as a slice that
// shrinks clockwise from the top, with the seconds left in the middle.
void DrawCooldown(ImDrawList* draw, ImVec2 min, ImVec2 max, float share,
                  uint32_t milliseconds) {
  constexpr float kTop = -std::numbers::pi_v<float> / 2;
  constexpr float kTurn = 2 * std::numbers::pi_v<float>;
  const ImVec2 middle{(min.x + max.x) / 2, (min.y + max.y) / 2};
  // Inside the slot's brass.
  const float inset = Ui(2.5f);
  draw->PushClipRect({min.x + inset, min.y + inset},
                     {max.x - inset, max.y - inset}, true);
  draw->PathLineTo(middle);
  draw->PathArcTo(middle, max.x - min.x, kTop + kTurn * (1.0f - share),
                  kTop + kTurn, 32);
  draw->PathFillConcave(IM_COL32(0, 0, 0, 175));
  // The edge of the slice, bright, as it sweeps round.
  const float edge = kTop + kTurn * (1.0f - share);
  draw->AddLine(middle,
                {middle.x + std::cos(edge) * (max.x - min.x),
                 middle.y + std::sin(edge) * (max.x - min.x)},
                Faded(colors::kGold, 0.6f), Ui(1.2f));
  draw->PopClipRect();
  DrawCentered(draw, GetFonts().bold, middle, Ui(22.0f), colors::kGoldLight,
               std::to_string(static_cast<int>(
                   std::ceil(static_cast<float>(milliseconds) / 1000.0f))));
}

// A skill on a disc, for the arcs and the attack button, with its icon, a slice
// for its cooldown, and Learn or the level it needs while unknown. The rim
// lights while a finger is on it.
void DrawDisc(ImDrawList* draw, const Circle& disc, const HotbarSlot& slot,
              bool held) {
  const ImVec2 centre{disc.centre.x, disc.centre.y};
  const float radius = disc.radius;
  draw->AddCircleFilled(centre, radius, Faded(colors::kNight, 0.8f));
  const ImVec2 min{centre.x - radius, centre.y - radius};
  const ImVec2 max{centre.x + radius, centre.y + radius};
  DrawSlotIcon(draw, min, max, Icon(slot.skill->look().icon()).c_str(),
               slot.no_target ? kNoTarget : SkillColor(*slot.skill),
               slot.known ? 1.0f : 0.3f);
  if (slot.cooling > 0) {
    constexpr float kTop = -std::numbers::pi_v<float> / 2;
    constexpr float kTurn = 2 * std::numbers::pi_v<float>;
    const float share =
        std::min(static_cast<float>(slot.cooling) /
                     static_cast<float>(slot.skill->cooldown_ms()),
                 1.0f);
    draw->PathLineTo(centre);
    draw->PathArcTo(centre, radius, kTop + kTurn * (1.0f - share), kTop + kTurn,
                    32);
    draw->PathFillConcave(IM_COL32(0, 0, 0, 175));
    DrawCentered(draw, GetFonts().bold, centre, radius * 0.7f,
                 colors::kGoldLight,
                 std::to_string(static_cast<int>(
                     std::ceil(static_cast<float>(slot.cooling) / 1000.0f))));
  }
  if (!slot.known) {
    DrawCentered(draw, GetFonts().bold, {centre.x, max.y - radius * 0.35f},
                 radius * 0.42f, slot.reached ? colors::kGold : colors::kMuted,
                 slot.reached
                     ? Tr("Learn")
                     : absl::Substitute(Tr("Lv $0"), slot.skill->level()));
  }
  draw->AddCircle(centre, radius, held ? colors::kEmber : colors::kBrass, 0,
                  2.5f);
}

// Which slot a payload came from. ImGui copies it byte for byte.
struct Dragged {
  int slot = 0;
  ImVec2 grab;
};

}  // namespace

Hotbar::Hotbar(const SkillTable& skills) {
  // The swings Space goes on into are Space's, so they get no slot.
  std::set<uint32_t> follow;
  for (const auto& [id, skill] : skills.by_id) {
    follow.insert(skill.next());
  }
  const std::set<uint32_t> fishing = {
      skills.fishing.cast(), skills.fishing.wait(), skills.fishing.bite(),
      skills.fishing.reel()};
  for (const auto& [id, skill] : skills.by_id) {
    if (id != skills.attack && !follow.contains(id) && !fishing.contains(id)) {
      slots_.push_back(skill);
    }
  }
  std::ranges::stable_sort(slots_, {}, &skills::Skill::level);
  if (std::ssize(slots_) > kMostSlots) {
    slots_.resize(kMostSlots);
  }
  const auto swing = skills.by_id.find(skills.attack);
  if (swing != skills.by_id.end()) {
    slots_.insert(slots_.begin(), swing->second);
    swing_ = true;
  }
}

bool Hotbar::Know(const SkillTable& skills, const protocol::World& world) {
  const auto known = [&world](uint32_t id) {
    return std::ranges::find(world.skills(), id) != world.skills().end();
  };
  bool changed = std::erase_if(slots_, [&](const skills::Skill& slot) {
                   return slot.id() >= kDesigned && !known(slot.id());
                 }) > 0;
  for (const uint32_t id : world.skills()) {
    const auto design = skills.designs.find(id);
    const bool full = std::ssize(slots_) >= kMostSlots + (swing_ ? 1 : 0);
    if (design != skills.designs.end() && !full &&
        std::ranges::find(slots_, id, &skills::Skill::id) == slots_.end()) {
      slots_.push_back(design->second);
      changed = true;
    }
  }
  for (skills::Skill& slot : slots_) {
    const auto name = world.designs().find(slot.id());
    if (name != world.designs().end()) {
      slot.set_name(name->second);
    }
  }
  return changed;
}

std::vector<uint32_t> Hotbar::Order() const {
  std::vector<uint32_t> order;
  for (std::size_t slot = swing_ ? 1 : 0; slot < slots_.size(); ++slot) {
    order.push_back(slots_[slot].id());
  }
  return order;
}

void Hotbar::Arrange(const std::vector<uint32_t>& order) {
  const auto first = slots_.begin() + (swing_ ? 1 : 0);
  // Each skill's place in the order, or after them all if it isn't there.
  const auto place = [&order](const skills::Skill& skill) {
    const auto found = std::ranges::find(order, skill.id());
    return std::distance(order.begin(), found);
  };
  std::stable_sort(first, slots_.end(),
                   [&](const skills::Skill& a, const skills::Skill& b) {
                     return place(a) < place(b);
                   });
}

bool Hotbar::TakeRearranged() { return std::exchange(rearranged_, false); }

std::vector<HotbarSlot> Hotbar::Slots(const std::vector<Figure>& figures,
                                      const protocol::World& world,
                                      uint32_t target,
                                      uint32_t target_player) const {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  // Our level comes with our name, once a second, so the bar waits for it.
  if (you == figures.end() || you->level == 0) {
    return {};
  }
  const bool picked = std::ranges::any_of(figures, [&](const Figure& f) {
    return Picked(f, target, target_player) && f.to != protocol::MOTION_DEAD;
  });
  std::vector<HotbarSlot> slots;
  for (std::size_t slot = 0; slot < slots_.size(); ++slot) {
    const skills::Skill& skill = slots_[slot];
    const bool known =
        std::ranges::find(world.skills(), skill.id()) != world.skills().end();
    const skills::Effect& effect = skill.effect();
    const auto left = world.cooldowns().find(skill.id());
    const bool cooling =
        known && left != world.cooldowns().end() && skill.cooldown_ms() > 0;
    slots.push_back(
        {.skill = &skill,
         .swing = swing_ && slot == 0,
         .known = known,
         .reached = you->level >= static_cast<int>(skill.level()),
         .no_target = known && effect.damage() > 0 && !effect.all() && !picked,
         .cooling = cooling ? left->second : 0});
  }
  return slots;
}

std::optional<uint32_t> Hotbar::Build(const std::vector<Figure>& figures,
                                      const protocol::World& world,
                                      uint32_t target, uint32_t target_player,
                                      Vector2 bottom_middle) {
  const std::vector<HotbarSlot> shown =
      Slots(figures, world, target, target_player);
  if (shown.empty()) {
    return std::nullopt;
  }
  const float slot_size = Ui(kSlot);
  const float gap = Ui(kGap);
  const float padding = Ui(kPadding);
  // The swing and the number keys along the bottom, and the row on Shift
  // above them, past the swing's slot.
  const std::size_t first = swing_ ? 1 : 0;
  const std::size_t keyed = slots_.size() - first;
  const bool two_rows = keyed > kRow;
  const float columns =
      static_cast<float>(std::min(slots_.size(), first + kRow));
  const float rows = two_rows ? 2.0f : 1.0f;
  const ImVec2 size{
      columns * slot_size + (columns - 1.0f) * gap + 2.0f * padding,
      rows * slot_size + (rows - 1.0f) * gap + 2.0f * padding};
  ImGui::SetNextWindowPos({bottom_middle.x, bottom_middle.y}, ImGuiCond_Always,
                          {0.5f, 1.0f});
  ImGui::SetNextWindowSize(size);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
  ImGui::Begin("Hotbar", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav |
                   ImGuiWindowFlags_NoFocusOnAppearing |
                   ImGuiWindowFlags_NoSavedSettings);
  ImGui::PopStyleVar();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ImVec2 corner = ImGui::GetWindowPos();

  const std::optional<int> key = HotbarKey();
  std::optional<uint32_t> used;
  const ImGuiPayload* payload = ImGui::GetDragDropPayload();
  const bool dragging = payload != nullptr && payload->IsDataType(kPayload);
  Dragged from;
  if (dragging) {
    std::memcpy(&from, payload->Data, sizeof(from));
  }
  for (std::size_t slot = 0; slot < shown.size(); ++slot) {
    const skills::Skill& skill = slots_[slot];
    const bool known = shown[slot].known;
    // The swing stays on Space, at the front.
    const bool swing = shown[slot].swing;
    const bool above = slot >= first + kRow;
    const std::size_t column = above ? slot - kRow : slot;
    const float row = above || !two_rows ? 0.0f : 1.0f;
    const ImVec2 min{
        corner.x + padding + static_cast<float>(column) * (slot_size + gap),
        corner.y + padding + row * (slot_size + gap)};
    const ImVec2 max{min.x + slot_size, min.y + slot_size};
    ImGui::PushID(static_cast<int>(skill.id()));
    ImGui::SetCursorScreenPos(min);
    const bool clicked =
        ImGui::InvisibleButton("##slot", {slot_size, slot_size}) && known;
    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();

    // Dragged onto another, two skills swap.
    if (!swing && known &&
        ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
      // Held where the mouse went down on it.
      const ImVec2 down = ImGui::GetIO().MouseClickedPos[ImGuiMouseButton_Left];
      const Dragged dragged{.slot = static_cast<int>(slot),
                            .grab = {down.x - min.x, down.y - min.y}};
      ImGui::SetDragDropPayload(kPayload, &dragged, sizeof(dragged),
                                ImGuiCond_Once);
      ImGui::EndDragDropSource();
    }
    ImU32 edge = 0;
    bool source = false;
    if (dragging) {
      source = from.slot == static_cast<int>(slot);
      if (!swing && !source && ImGui::BeginDragDropTarget()) {
        edge = colors::kGood;
        if (ImGui::AcceptDragDropPayload(
                kPayload, ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
          std::swap(slots_[slot], slots_[static_cast<std::size_t>(from.slot)]);
          rearranged_ = true;
        }
        ImGui::EndDragDropTarget();
      }
    } else if (hovered && known) {
      edge = held ? colors::kEmber : colors::kGold;
    }

    DrawSlot(draw, min, max, edge);
    if (!known) {
      ImGui::PopID();
      continue;
    }
    const ImU32 color = shown[slot].no_target ? kNoTarget : SkillColor(skill);
    const float alpha = source ? 0.25f : 1.0f;
    DrawSlotIcon(draw, min, max, Icon(skill.look().icon()).c_str(), color,
                 alpha);
    if (source) {
      DrawDragged(Icon(skill.look().icon()).c_str(), color, slot_size,
                  from.grab);
    }
    if (hovered && !dragging) {
      if (skill.effect().weapon()) {
        ImGui::SetTooltip("%s\n%s", NameOf(skill),
                          Tr("A swing of what you hold."));
      } else if (skill.id() >= kDesigned) {
        ImGui::SetTooltip(
            "%s\n%s", NameOf(skill),
            absl::Substitute(Tr("You designed it. Ready again after $0 s."),
                             skill.cooldown_ms() / 1000)
                .c_str());
      } else {
        ImGui::SetTooltip(
            "%s\n%s", NameOf(skill),
            absl::Substitute(
                Tr("From a trainer, at level $0. Ready again after $1 s."),
                skill.level(), skill.cooldown_ms() / 1000)
                .c_str());
      }
    }
    const uint32_t cooling = shown[slot].cooling;
    if (cooling > 0) {
      DrawCooldown(draw, min, max,
                   std::min(static_cast<float>(cooling) /
                                static_cast<float>(skill.cooldown_ms()),
                            1.0f),
                   cooling);
    }
    // The swing's on Space, and the number keys count from the next, with
    // Shift for the row above.
    const int index = static_cast<int>(slot - first);
    const std::string label =
        swing ? Tr("Space")
              : (above ? "s" : "") + std::to_string(index % kRow + 1);
    DrawShadowedText(draw, GetFonts().bold, Ui(13.0f),
                     {min.x + Ui(5.0f), min.y + Ui(2.0f)}, colors::kPaper,
                     label.c_str());
    if (clicked || (!swing && key == index)) {
      used = skill.id();
    }
    ImGui::PopID();
  }
  ImGui::End();
  return used;
}

std::optional<uint32_t> Hotbar::BuildArcs(const std::vector<Figure>& figures,
                                          const protocol::World& world,
                                          uint32_t target,
                                          uint32_t target_player,
                                          const TouchControls& controls) {
  const std::vector<HotbarSlot> shown =
      Slots(figures, world, target, target_player);
  if (shown.empty() || controls.skills.empty()) {
    return std::nullopt;
  }
  const Fingers& fingers = TouchFingers();
  // Under the windows, so that one over them takes the finger, as it does.
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const std::size_t first = swing_ ? 1 : 0;
  if (swing_) {
    DrawDisc(draw, controls.attack, shown.front(), fingers.Held(kAttackButton));
  }
  // The other skills, as many as the arcs have room for at a time, a page
  // each, which the page's button turns.
  const std::size_t room = controls.skills.size();
  const std::size_t pages = (shown.size() - first + room - 1) / room;
  if (pages > 1 && fingers.Pressed(kPageButton)) {
    page_ = (page_ + 1) % pages;
  }
  page_ = std::min(page_, pages > 0 ? pages - 1 : 0);
  std::optional<uint32_t> used;
  for (std::size_t place = 0; place < room; ++place) {
    const std::size_t slot = first + page_ * room + place;
    if (slot >= shown.size()) {
      break;
    }
    const int button = SkillButton(static_cast<int>(place));
    DrawDisc(draw, controls.skills[place], shown[slot], fingers.Held(button));
    if (shown[slot].known && fingers.Pressed(button)) {
      used = shown[slot].skill->id();
    }
  }
  if (pages > 1) {
    const ImVec2 centre{controls.page.centre.x, controls.page.centre.y};
    DrawIconButton(draw, centre, controls.page.radius, ICON_FA_ROTATE,
                   fingers.Held(kPageButton));
    DrawCentered(draw, GetFonts().bold,
                 {centre.x, centre.y + controls.page.radius * 0.62f},
                 controls.page.radius * 0.42f, colors::kGoldLight,
                 absl::StrCat(page_ + 1, "/", pages));
  }
  return used;
}

}  // namespace nanommo
