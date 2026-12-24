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
#include "client/ui/looks/grounds.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr float kRowGap = 14.0f;
constexpr float kPadding = 12.0f;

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
  looks::DrawSkillDisc(draw, {disc.centre.x, disc.centre.y}, disc.radius,
                       FaceOf(slot, ""), held);
}

std::string KeyLabel(std::size_t slot) {
  const bool above = slot >= static_cast<std::size_t>(Hotbar::kRow);
  std::string number = std::to_string((slot + 1) % Hotbar::kRow);
  if (!above) {
    return number;
  }
  return absl::StrCat(Tr("Shift"), " ", number);
}

}  // namespace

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
  // Follow-ups of a combo and the fishing skills can't be placed.
  for (const auto& [id, skill] : skills.by_id) {
    barred_.insert(skill.next());
  }
  barred_.insert({skills.fishing.cast(), skills.fishing.wait(),
                  skills.fishing.bite(), skills.fishing.reel()});
  if (skills.by_id.contains(skills.attack)) {
    attack_ = skills.attack;
    barred_.erase(attack_);
  }
  Arrange({});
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
    if (barred_.contains(id) || id == attack_) {
      continue;
    }
    if (const skills::Skill* skill = Find(id)) {
      learnt.push_back(skill);
    }
  }
  std::ranges::stable_sort(learnt, {}, [](const skills::Skill* skill) {
    return std::pair{skill->id() >= kDesigned, skill->level()};
  });
  if (const skills::Skill* attack = Find(attack_)) {
    learnt.insert(learnt.begin(), attack);
  }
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
    slots_.fill(0);
    std::size_t slot = 0;
    for (const skills::Skill* skill : Learnt(world)) {
      if (slot == slots_.size()) {
        break;
      }
      slots_[slot++] = skill->id();
    }
    rearranged_ = true;
  }
  // The first list contains what the character already knew, so report nothing.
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

std::vector<uint32_t> Hotbar::FromNine(
    const std::vector<uint32_t>& order) const {
  constexpr std::size_t kNine = 9;
  std::vector<uint32_t> slots;
  if (order.empty()) {
    return slots;
  }
  slots.assign(kMostSlots, 0);
  slots[0] = attack_;
  for (std::size_t slot = 0; slot < order.size() && slot < 2 * kNine; ++slot) {
    slots[slot < kNine ? slot + 1 : slot - kNine + kRow] = order[slot];
  }
  return slots;
}

void Hotbar::Arrange(const std::vector<uint32_t>& order) {
  slots_.fill(0);
  unfilled_ = order.empty();
  if (unfilled_) {
    slots_[0] = attack_;
  }
  for (std::size_t slot = 0; slot < order.size() && slot < slots_.size();
       ++slot) {
    const uint32_t id = order[slot];
    // The server sends designed skills with the world, not in the content.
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
  std::vector<HotbarSlot> slots;
  slots.reserve(slots_.size());
  for (const uint32_t id : slots_) {
    slots.push_back(SlotOf(id, world, picked));
  }
  return slots;
}

HotbarSlot Hotbar::SlotOf(uint32_t id, const protocol::World& world,
                          bool picked) const {
  HotbarSlot slot{.swing = id != 0 && id == attack_};
  const bool known = id != 0 && (id == attack_ || EmoteOf(id) != 0 ||
                                 std::ranges::find(world.skills(), id) !=
                                     world.skills().end());
  slot.skill = known ? Find(id) : nullptr;
  if (slot.skill == nullptr) {
    return slot;
  }
  slot.no_target = NeedsTarget(slot.skill->effect()) && !picked;
  const auto left = world.cooldowns().find(id);
  if (left != world.cooldowns().end() && slot.skill->cooldown_ms() > 0) {
    slot.cooling = left->second;
  }
  return slot;
}

std::optional<uint32_t> Hotbar::Build(const Input& input,
                                      const std::vector<Figure>& figures,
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
  const float slot_size = Ui(looks::kSkillSlot);
  const float gap = Ui(looks::kSkillGap);
  const float row_gap = Ui(kRowGap);
  const float padding = Ui(kPadding);
  const ImGuiPayload* payload = ImGui::GetDragDropPayload();
  const bool dragging =
      payload != nullptr && payload->IsDataType(kSkillPayload);
  DraggedSkill from;
  if (dragging) {
    std::memcpy(&from, payload->Data, sizeof(from));
  }
  const bool two_rows =
      arranged || dragging ||
      std::any_of(shown.begin() + kRow, shown.end(),
                  [](const HotbarSlot& slot) { return slot.skill != nullptr; });
  const float rows = two_rows ? 2.0f : 1.0f;
  const ImVec2 size{
      kRow * slot_size + (kRow - 1) * gap + 2.0f * padding,
      rows * slot_size + (rows - 1.0f) * row_gap + 2.0f * padding};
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
  draw->PushClipRectFullScreen();

  if (dragging && from.slot >= 0 &&
      ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
      !ImGui::IsMouseHoveringRect(
          corner, {corner.x + size.x, corner.y + size.y}, false)) {
    Remove(from.slot);
  }

  std::optional<int> key = input.HotbarKey();
  if (key && *key >= kRow && slots_[static_cast<std::size_t>(*key)] == 0) {
    // Shift also runs.
    *key -= kRow;
  }
  std::optional<uint32_t> used;
  for (std::size_t index = 0; index < shown.size(); ++index) {
    const HotbarSlot& here = shown[index];
    const skills::Skill* skill = here.skill;
    const int slot = static_cast<int>(index);
    const bool above = slot >= kRow;
    if (above && !two_rows) {
      continue;
    }
    const float side = slot_size;
    const float up = above ? slot_size + row_gap : 0.0f;
    const ImVec2 min{corner.x + padding +
                         static_cast<float>(slot % kRow) * (slot_size + gap),
                     corner.y + size.y - padding - side - up};
    const ImVec2 max{min.x + side, min.y + side};
    ImGui::PushID(static_cast<int>(index));
    ImGui::SetCursorScreenPos(min);
    const bool clicked =
        ImGui::InvisibleButton("##slot", {side, side}) && skill != nullptr;
    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();

    if (skill != nullptr &&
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
      if (!source && ImGui::BeginDragDropTarget()) {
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

    looks::SkillFace face = FaceOf(here, KeyLabel(index));
    face.waits = face.waits || source;
    looks::DrawSkillBlock(
        draw, min, max, face,
        edge != 0 ? looks::InkFor(edge, looks::Ground::kInk) : 0);
    if (source) {
      const ImVec2 mouse = ImGui::GetMousePos();
      const ImVec2 at{mouse.x - from.grab.x, mouse.y - from.grab.y};
      looks::DrawSkillBlock(ImGui::GetForegroundDrawList(), at,
                            {at.x + side, at.y + side}, FaceOf(here, ""),
                            looks::InkFor(colors::kGold, looks::Ground::kInk));
    }
    if (skill == nullptr) {
      ImGui::PopID();
      continue;
    }

    if (hovered && !dragging) {
      CentredTooltip(NameOf(*skill), {SkillLine(*skill)});
    }

    if ((clicked || key == slot) && !here.no_target) {
      used = skill->id();
    }
    if (key == slot && skill->id() == attack_) {
      attack_key_ = slot;
    }
    ImGui::PopID();
  }
  FadeWhenLeftAlone();
  ImGui::End();
  return used;
}

std::optional<uint32_t> Hotbar::BuildArcs(const Fingers& fingers,
                                          const std::vector<Figure>& figures,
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
      all, std::back_inserter(shown), [this](const HotbarSlot& slot) {
        return slot.skill != nullptr && slot.skill->id() != attack_;
      });
  // Behind the windows, which also take touches first.
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  if (attack_ != 0) {
    DrawDisc(draw, controls.attack,
             SlotOf(attack_, world,
                    std::ranges::any_of(figures,
                                        [&](const Figure& f) {
                                          return Picked(f, target,
                                                        target_player) &&
                                                 f.to != protocol::MOTION_DEAD;
                                        })),
             fingers.Held(kAttackButton));
  }
  const std::size_t room = controls.skills.size();
  const std::size_t pages = (shown.size() + room - 1) / room;
  if (pages > 1 && fingers.Pressed(kPageButton)) {
    page_ = (page_ + 1) % pages;
  }
  page_ = std::min(page_, pages > 0 ? pages - 1 : 0);
  std::optional<uint32_t> used;
  for (std::size_t place = 0; place < room; ++place) {
    const std::size_t slot = page_ * room + place;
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
    looks::DrawPageDisc(draw, centre, controls.page.radius,
                        absl::StrCat(page_ + 1, "/", pages),
                        fingers.Held(kPageButton));
  }
  return used;
}

}  // namespace nanommo
