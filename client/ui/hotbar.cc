#include "client/ui/hotbar.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <map>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/input.h"
#include "client/platform/touch.h"
#include "client/render/picking.h"
#include "client/ui/icon.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/look.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// In points, at a scale of one.
constexpr float kSlot = 54.0f;
constexpr float kGap = 6.0f;
constexpr float kKeysUnder = 26.0f;
constexpr float kPadding = 12.0f;

constexpr ImU32 kNoTarget = IM_COL32(242, 77, 64, 255);

void DrawCentered(ImDrawList* draw, ImFont* font, ImVec2 at, float size,
                  ImU32 color, const std::string& text) {
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str());
  DrawShadowedText(draw, font, size, {at.x - extent.x / 2, at.y - extent.y / 2},
                   color, text.c_str());
}

void DrawCooldown(ImDrawList* draw, ImVec2 min, ImVec2 max, float share,
                  uint32_t milliseconds) {
  constexpr float kTop = -std::numbers::pi_v<float> / 2;
  constexpr float kTurn = 2 * std::numbers::pi_v<float>;
  const ImVec2 middle{(min.x + max.x) / 2, (min.y + max.y) / 2};
  const float inset = Ui(2.5f);
  draw->PushClipRect({min.x + inset, min.y + inset},
                     {max.x - inset, max.y - inset}, true);
  draw->PathLineTo(middle);
  draw->PathArcTo(middle, max.x - min.x, kTop + kTurn * (1.0f - share),
                  kTop + kTurn, 32);
  draw->PathFillConcave(IM_COL32(0, 0, 0, 175));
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

looks::SkillFace FaceOf(const HotbarSlot& slot, std::string key) {
  looks::SkillFace face{.key = std::move(key)};
  if (slot.skill == nullptr) {
    return face;
  }
  face.icon = slot.skill->look().icon();
  face.waits = slot.no_target;
  if (slot.cooling > 0) {
    face.cooling = std::min(static_cast<float>(slot.cooling) /
                                static_cast<float>(slot.skill->cooldown_ms()),
                            1.0f);
    face.seconds = static_cast<float>(slot.cooling) / 1000.0f;
  }
  return face;
}

void DrawDisc(ImDrawList* draw, const Circle& disc, const HotbarSlot& slot,
              bool held) {
  const ImVec2 centre{disc.centre.x, disc.centre.y};
  const float radius = disc.radius;
  if (looks::Drawn()) {
    looks::DrawSkillDisc(draw, centre, radius, FaceOf(slot, ""), held);
    return;
  }
  draw->AddCircleFilled(centre, radius, Faded(colors::kNight, 0.8f));
  const ImVec2 min{centre.x - radius, centre.y - radius};
  const ImVec2 max{centre.x + radius, centre.y + radius};
  DrawSlotIcon(draw, min, max, Icon(slot.skill->look().icon()).c_str(),
               slot.no_target ? kNoTarget : SkillColor(*slot.skill));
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
  draw->AddCircle(centre, radius, held ? colors::kEmber : colors::kBrass, 0,
                  2.5f);
}

// 1 to 9, and s1 to s9 on Shift.
std::string KeyLabel(std::size_t slot) {
  const bool above = slot >= static_cast<std::size_t>(Hotbar::kRow);
  const std::string number = std::to_string(slot % Hotbar::kRow + 1);
  if (!above) {
    return number;
  }
  return looks::Modern() ? absl::StrCat(Tr("Shift"), " ", number)
                         : absl::StrCat("s", number);
}

}  // namespace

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

std::string SkillLine(const skills::Skill& skill) {
  if (EmoteOf(skill.id()) != 0) {
    return Tr("An emote, which the players nearby see, anywhere.");
  }
  if (skill.effect().weapon()) {
    return Tr("A swing of what you hold.");
  }
  if (skill.id() >= kDesigned) {
    return absl::Substitute(Tr("You designed it. Ready again after $0 s."),
                            skill.cooldown_ms() / 1000);
  }
  return absl::Substitute(
      Tr("From a trainer, at level $0. Ready again after $1 s."), skill.level(),
      skill.cooldown_ms() / 1000);
}

Hotbar::Hotbar(const SkillTable& skills,
               const std::map<uint32_t, skills::Emote>& emotes)
    : skills_(&skills) {
  for (const auto& [id, emote] : emotes) {
    skills::Skill& skill = emotes_[EmoteSkill(id)];
    skill.set_id(EmoteSkill(id));
    skill.set_name(absl::StrCat("/", emote.name()));
    skill.mutable_look()->set_icon(emote.icon());
  }
  // The swings Space goes on into are Space's, and fishing has the rod.
  for (const auto& [id, skill] : skills.by_id) {
    barred_.insert(skill.next());
  }
  barred_.insert({skills.fishing.cast(), skills.fishing.wait(),
                  skills.fishing.bite(), skills.fishing.reel(), skills.attack});
  if (skills.by_id.contains(skills.attack)) {
    swing_ = skills.attack;
  }
}

const skills::Skill* Hotbar::Find(uint32_t id) const {
  if (const auto found = skills_->by_id.find(id);
      found != skills_->by_id.end()) {
    return &found->second;
  }
  if (const auto found = designed_.find(id); found != designed_.end()) {
    return &found->second;
  }
  if (const auto found = emotes_.find(id); found != emotes_.end()) {
    return &found->second;
  }
  if (const auto found = skills_->designs.find(id);
      found != skills_->designs.end()) {
    return &found->second;
  }
  return nullptr;
}

std::vector<const skills::Skill*> Hotbar::Learnt(
    const protocol::World& world) const {
  std::vector<const skills::Skill*> learnt;
  for (const uint32_t id : world.skills()) {
    if (barred_.contains(id)) {
      continue;
    }
    if (const skills::Skill* skill = Find(id)) {
      learnt.push_back(skill);
    }
  }
  std::ranges::stable_sort(learnt, {}, [](const skills::Skill* skill) {
    return std::pair{skill->id() >= kDesigned, skill->level()};
  });
  return learnt;
}

std::optional<std::string> Hotbar::KeyOf(uint32_t skill) const {
  const auto found = std::ranges::find(slots_, skill);
  if (skill == 0 || found == slots_.end()) {
    return std::nullopt;
  }
  return KeyLabel(static_cast<std::size_t>(found - slots_.begin()));
}

void Hotbar::Place(uint32_t skill, int slot) {
  if (skill == 0 || barred_.contains(skill)) {
    return;
  }
  const auto was = std::ranges::find(slots_, skill);
  if (slot < 0 || slot >= kMostSlots) {
    if (was != slots_.end()) {
      *was = 0;
      rearranged_ = true;
    }
    return;
  }
  uint32_t& here = slots_[static_cast<std::size_t>(slot)];
  if (was != slots_.end()) {
    *was = here;
  }
  here = skill;
  rearranged_ = true;
}

void Hotbar::Add(uint32_t skill) {
  const auto empty = std::ranges::find(slots_, 0u);
  if (std::ranges::find(slots_, skill) == slots_.end() &&
      empty != slots_.end()) {
    Place(skill, static_cast<int>(empty - slots_.begin()));
  }
}

void Hotbar::Remove(int slot) {
  if (slot >= 0 && slot < kMostSlots) {
    slots_[static_cast<std::size_t>(slot)] = 0;
    rearranged_ = true;
  }
}

std::vector<uint32_t> Hotbar::Know(const protocol::World& world) {
  for (const uint32_t id : world.skills()) {
    const auto design = skills_->designs.find(id);
    if (design == skills_->designs.end()) {
      continue;
    }
    skills::Skill named = design->second;
    if (const auto name = world.designs().find(id);
        name != world.designs().end()) {
      named.set_name(name->second);
    }
    designed_[id] = std::move(named);
  }
  if (unfilled_ && world.skills_size() > 0) {
    unfilled_ = false;
    std::size_t slot = 0;
    for (const skills::Skill* skill : Learnt(world)) {
      if (slot == slots_.size()) {
        break;
      }
      slots_[slot++] = skill->id();
    }
    rearranged_ = true;
  }
  // The first skills the world lists are the ones the player came in knowing.
  std::vector<uint32_t> fresh;
  if (world.skills_size() == 0) {
    return fresh;
  }
  std::set<uint32_t> now;
  for (const skills::Skill* skill : Learnt(world)) {
    now.insert(skill->id());
    if (learnt_ && !learnt_->contains(skill->id())) {
      fresh.push_back(skill->id());
    }
  }
  learnt_ = std::move(now);
  return fresh;
}

std::vector<uint32_t> Hotbar::Order() const {
  std::vector<uint32_t> order(slots_.begin(), slots_.end());
  while (!order.empty() && order.back() == 0) {
    order.pop_back();
  }
  return order;
}

void Hotbar::Arrange(const std::vector<uint32_t>& order) {
  slots_.fill(0);
  unfilled_ = order.empty();
  for (std::size_t slot = 0; slot < order.size() && slot < slots_.size();
       ++slot) {
    const uint32_t id = order[slot];
    // The content doesn't know designed skills, which come with the world.
    const bool known = skills_->by_id.contains(id) || id >= kDesigned;
    if (id != 0 && known && !barred_.contains(id) &&
        std::ranges::find(slots_, id) == slots_.end()) {
      slots_[slot] = id;
    }
  }
}

bool Hotbar::TakeRearranged() { return std::exchange(rearranged_, false); }

std::vector<HotbarSlot> Hotbar::Slots(const std::vector<Figure>& figures,
                                      const protocol::World& world,
                                      uint32_t target,
                                      uint32_t target_player) const {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end() || you->level == 0) {
    return {};
  }
  const bool picked = std::ranges::any_of(figures, [&](const Figure& f) {
    return Picked(f, target, target_player) && f.to != protocol::MOTION_DEAD;
  });
  const auto slot_of = [&](uint32_t id, bool swing) {
    HotbarSlot slot{.swing = swing};
    const bool known =
        id != 0 && (EmoteOf(id) != 0 || std::ranges::find(world.skills(), id) !=
                                            world.skills().end());
    slot.skill = known || swing ? Find(id) : nullptr;
    if (slot.skill == nullptr) {
      return slot;
    }
    const skills::Effect& effect = slot.skill->effect();
    slot.no_target = NeedsTarget(effect) && !picked;
    const auto left = world.cooldowns().find(id);
    if (left != world.cooldowns().end() && slot.skill->cooldown_ms() > 0) {
      slot.cooling = left->second;
    }
    return slot;
  };
  std::vector<HotbarSlot> slots;
  if (swing_ != 0) {
    slots.push_back(slot_of(swing_, true));
  }
  for (const uint32_t id : slots_) {
    slots.push_back(slot_of(id, false));
  }
  return slots;
}

std::optional<uint32_t> Hotbar::Build(const std::vector<Figure>& figures,
                                      const protocol::World& world,
                                      uint32_t target, uint32_t target_player,
                                      Vector2 bottom_middle, bool arranged) {
  std::vector<HotbarSlot> shown = Slots(figures, world, target, target_player);
  if (arranged) {
    for (HotbarSlot& slot : shown) {
      slot.no_target = false;
      slot.cooling = 0;
    }
  }
  if (shown.empty()) {
    return std::nullopt;
  }
  const bool cut = looks::Drawn();
  const float slot_size = Ui(cut ? looks::kSkillSlot : kSlot);
  const float gap = Ui(cut ? looks::kSkillGap : kGap);
  // The keys are under the slots in the modern look.
  const float row_gap = looks::Modern() ? Ui(kKeysUnder) : gap;
  const float padding = Ui(kPadding);
  const float swing_size = cut ? Ui(looks::kFirstSlot) : slot_size;
  const float swing_gap = cut ? Ui(looks::kFirstGap) : gap;
  const ImGuiPayload* payload = ImGui::GetDragDropPayload();
  const bool dragging =
      payload != nullptr && payload->IsDataType(kSkillPayload);
  DraggedSkill from;
  if (dragging) {
    std::memcpy(&from, payload->Data, sizeof(from));
  }
  const std::size_t first = swing_ != 0 ? 1 : 0;
  const bool two_rows =
      arranged || dragging ||
      std::any_of(shown.begin() + static_cast<std::ptrdiff_t>(first + kRow),
                  shown.end(),
                  [](const HotbarSlot& slot) { return slot.skill != nullptr; });
  const float rows = two_rows ? 2.0f : 1.0f;
  const float swings = first != 0 ? swing_size + swing_gap : 0.0f;
  const float tall = rows * slot_size + (rows - 1.0f) * row_gap;
  const ImVec2 size{
      swings + kRow * slot_size + (kRow - 1) * gap + 2.0f * padding,
      (first != 0 ? std::max(tall, swing_size) : tall) + 2.0f * padding};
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
  box_ = {{corner.x, corner.y}, {corner.x + size.x, corner.y + size.y}};
  if (looks::Modern()) {
    draw->PushClipRectFullScreen();
  }

  if (dragging && from.slot >= 0 &&
      ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
      !ImGui::IsMouseHoveringRect(
          corner, {corner.x + size.x, corner.y + size.y}, false)) {
    Remove(from.slot);
  }

  const std::optional<int> key = HotbarKey();
  std::optional<uint32_t> used;
  for (std::size_t index = 0; index < shown.size(); ++index) {
    const HotbarSlot& here = shown[index];
    const skills::Skill* skill = here.skill;
    const bool swing = here.swing;
    const int slot = static_cast<int>(index - first);
    const bool above = !swing && slot >= kRow;
    if (above && !two_rows) {
      continue;
    }
    const float side = swing ? swing_size : slot_size;
    const float up = above ? slot_size + row_gap : 0.0f;
    const ImVec2 min{corner.x + padding +
                         (swing ? 0.0f
                                : swings + static_cast<float>(slot % kRow) *
                                               (slot_size + gap)),
                     corner.y + size.y - padding - side - up};
    const ImVec2 max{min.x + side, min.y + side};
    ImGui::PushID(static_cast<int>(index));
    ImGui::SetCursorScreenPos(min);
    const bool clicked =
        ImGui::InvisibleButton("##slot", {side, side}) && skill != nullptr;
    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();

    if (!swing && skill != nullptr &&
        ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
      const ImVec2 down = ImGui::GetIO().MouseClickedPos[ImGuiMouseButton_Left];
      const DraggedSkill dragged{.slot = slot,
                                 .skill = skill->id(),
                                 .grab = {down.x - min.x, down.y - min.y}};
      ImGui::SetDragDropPayload(kSkillPayload, &dragged, sizeof(dragged),
                                ImGuiCond_Once);
      ImGui::EndDragDropSource();
    }
    ImU32 edge = 0;
    const bool source = dragging && from.slot >= 0 && from.slot == slot;
    if (dragging) {
      if (!swing && !source && ImGui::BeginDragDropTarget()) {
        edge = colors::kGood;
        if (ImGui::AcceptDragDropPayload(
                kSkillPayload, ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
          Place(from.skill, slot);
        }
        ImGui::EndDragDropTarget();
      }
    } else if (hovered && skill != nullptr) {
      edge = held ? colors::kEmber : colors::kGold;
    }

    if (cut) {
      looks::SkillFace face = FaceOf(
          here, swing ? Tr("Space") : KeyLabel(static_cast<std::size_t>(slot)));
      face.waits = face.waits || source;
      looks::DrawSkillBlock(
          draw, min, max, face,
          edge != 0 ? looks::InkFor(edge, looks::Ground::kInk) : 0);
      if (source) {
        const ImVec2 mouse = ImGui::GetMousePos();
        const ImVec2 at{mouse.x - from.grab.x, mouse.y - from.grab.y};
        looks::DrawSkillBlock(
            ImGui::GetForegroundDrawList(), at, {at.x + side, at.y + side},
            FaceOf(here, ""),
            looks::InkFor(colors::kGold, looks::Ground::kInk));
      }
    } else {
      DrawSlot(draw, min, max, edge);
    }
    if (skill == nullptr) {
      ImGui::PopID();
      continue;
    }
    const ImU32 color = here.no_target ? kNoTarget : SkillColor(*skill);
    if (!cut) {
      DrawSlotIcon(draw, min, max, Icon(skill->look().icon()).c_str(), color,
                   source ? 0.25f : 1.0f);
      if (source) {
        DrawDragged(Icon(skill->look().icon()).c_str(), color, slot_size,
                    from.grab);
      }
    }
    if (hovered && !dragging) {
      CentredTooltip(NameOf(*skill), {SkillLine(*skill)});
    }
    if (here.cooling > 0 && !cut) {
      DrawCooldown(draw, min, max,
                   std::min(static_cast<float>(here.cooling) /
                                static_cast<float>(skill->cooldown_ms()),
                            1.0f),
                   here.cooling);
    }
    if ((clicked || (!swing && key == slot)) && !here.no_target) {
      used = skill->id();
    }
    ImGui::PopID();
  }
  FadeWhenLeftAlone();
  ImGui::End();
  return used;
}

std::optional<uint32_t> Hotbar::BuildArcs(const std::vector<Figure>& figures,
                                          const protocol::World& world,
                                          uint32_t target,
                                          uint32_t target_player,
                                          const TouchControls& controls) {
  const std::vector<HotbarSlot> all =
      Slots(figures, world, target, target_player);
  if (all.empty() || controls.skills.empty()) {
    return std::nullopt;
  }
  std::vector<HotbarSlot> shown;
  std::ranges::copy_if(
      all, std::back_inserter(shown),
      [](const HotbarSlot& slot) { return slot.skill != nullptr; });
  const Fingers& fingers = TouchFingers();
  // Under the windows, for one over them to take the finger.
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const std::size_t first = !shown.empty() && shown.front().swing ? 1 : 0;
  if (first == 1) {
    DrawDisc(draw, controls.attack, shown.front(), fingers.Held(kAttackButton));
  }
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
    if (fingers.Pressed(button) && !shown[slot].no_target) {
      used = shown[slot].skill->id();
    }
  }
  if (pages > 1) {
    const ImVec2 centre{controls.page.centre.x, controls.page.centre.y};
    if (looks::Drawn()) {
      looks::DrawPageDisc(draw, centre, controls.page.radius,
                          absl::StrCat(page_ + 1, "/", pages),
                          fingers.Held(kPageButton));
      return used;
    }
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
