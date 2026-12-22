#include "client/ui/character_screen.h"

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
#include "absl/strings/str_format.h"
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/bag_window.h"
#include "client/ui/looks/look.h"
#include "client/ui/looks/modern.h"
#include "client/ui/looks/press.h"
#include "client/ui/theme.h"
#include "client/ui/worth.h"
#include "common/protocol/places.h"

namespace nanommo {

namespace {

// In points, at a scale of one.
constexpr float kSlot = 52.0f;
constexpr float kGap = 10.0f;
constexpr ImVec2 kStage{250.0f, 328.0f};

constexpr Camera3D kPreviewCamera{
    .position = {0.0f, 0.95f, 4.2f},
    .target = {0.0f, 0.9f, 0.0f},
    .up = {0.0f, 1.0f, 0.0f},
    .fovy = 35.0f,
    .projection = CAMERA_PERSPECTIVE,
};

// The page's, by the screen's height, and as wide by its own.
constexpr float kLargeShare = 0.82f;
constexpr float kLargeWide = 0.66f;
constexpr Camera3D kLargeCamera{
    .position = {0.0f, 1.02f, 5.4f},
    .target = {0.0f, 0.98f, 0.0f},
    .up = {0.0f, 1.0f, 0.0f},
    .fovy = 22.5f,
    .projection = CAMERA_PERSPECTIVE,
};

constexpr std::array<items::Slot, 5> kLeft = {
    items::SLOT_HEAD, items::SLOT_BACK, items::SLOT_BODY, items::SLOT_LEGS,
    items::SLOT_FEET};
constexpr std::array<items::Slot, 4> kRight = {
    items::SLOT_MAIN_HAND, items::SLOT_OFF_HAND, items::SLOT_PET,
    items::SLOT_MOUNT};

}  // namespace

void CharacterScreen::Render(const Renderer& renderer, bool large) {
  if (!visible_ && !large) {
    return;
  }
  const std::vector<Figure>& figures = renderer.figures();
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end()) {
    return;
  }
  Figure idle = *you;
  idle.position = {};
  idle.yaw = 0.3f;
  idle.from = protocol::MOTION_IDLE;
  idle.to = protocol::MOTION_IDLE;
  idle.to_time = static_cast<float>(GetTime());
  idle.blend = 1.0f;
  idle.riding = false;
  if (!large) {
    preview_.RenderPreview(renderer, idle, kPreviewCamera);
    return;
  }
  const int height = std::max(
      static_cast<int>(kLargeShare * static_cast<float>(GetRenderHeight())), 1);
  if (!large_ || large_->texture().height != height) {
    large_.reset();
    large_.emplace(static_cast<int>(kLargeWide * static_cast<float>(height)),
                   height);
    SetTextureFilter(large_->texture(), TEXTURE_FILTER_BILINEAR);
  }
  large_->RenderPreview(renderer, idle, kLargeCamera);
}

std::optional<protocol::ItemAction> CharacterScreen::BuildPage(
    const MenuPage& page, const std::vector<Figure>& figures,
    const protocol::World& world, const protocol::Inventory& bag) {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end()) {
    return std::nullopt;
  }
  if (large_) {
    const float tall = page.tall() + Ui(page.small ? 24.0f : 64.0f);
    const float wide = tall * kLargeWide;
    const float middle = page.min.x + page.wide() * (page.small ? 0.4f : 0.47f);
    const float foot = page.max.y + Ui(page.small ? 6.0f : 14.0f);
    ImGui::GetWindowDrawList()->AddImage(
        static_cast<ImTextureID>(large_->texture().id),
        {middle - wide / 2.0f, foot - tall}, {middle + wide / 2.0f, foot},
        {0.0f, 1.0f}, {1.0f, 0.0f});
  }
  DrawNumbers(page, *you, world, bag);
  if (!page.small) {
    DrawWorth(page, *you, bag);
  }
  return BuildGear(page, bag);
}

void CharacterScreen::DrawNumbers(const MenuPage& page, const Figure& you,
                                  const protocol::World& world,
                                  const protocol::Inventory& bag) const {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const Fonts& fonts = GetFonts();
  const float wide = Ui(page.small ? 250.0f : 380.0f);
  const float left = page.min.x;
  float y = page.min.y;
  y += looks::Say(draw, fonts.title, Ui(page.small ? 36.0f : 60.0f), {left, y},
                  looks::kChalk, you.name);
  const std::string about =
      you.guild.empty()
          ? absl::Substitute(Tr("Level $0"), you.level)
          : absl::Substitute(Tr("Level $0, of $1"), you.level, you.guild);
  y += looks::Say(draw, fonts.text, Ui(19.0f), {left, y + Ui(2.0f)},
                  looks::kAsh, about);
  if (const auto faction = factions_.find(you.faction);
      faction != factions_.end()) {
    const Color color = GetColor(faction->second.color());
    const float top = y + Ui(8.0f);
    draw->AddRectFilled({left, top + Ui(5.0f)},
                        {left + Ui(12.0f), top + Ui(17.0f)},
                        IM_COL32(color.r, color.g, color.b, 255));
    y += Ui(8.0f) + looks::Say(draw, fonts.text, Ui(19.0f),
                               {left + Ui(22.0f), top}, looks::kChalk,
                               NameOf(faction->second));
  }
  y += Ui(page.small ? 10.0f : 38.0f);
  const float row = Ui(page.small ? 30.0f : 44.0f);
  const auto number = [&](const std::string& name, const std::string& value) {
    looks::Say(draw, fonts.text, Ui(18.0f), {left, y + Ui(3.0f)}, looks::kAsh,
               name);
    looks::SayRight(draw, fonts.bold, Ui(22.0f), {left + wide, y},
                    looks::kChalk, value);
    y += row;
    looks::Hairline(draw, {left, y - Ui(11.0f)}, {left + wide, y - Ui(11.0f)},
                    Faded(looks::kChalk, 0.18f));
  };
  number(Tr("Health"), absl::StrCat(you.health, " / ", you.max_health));
  number(Tr("Experience"),
         absl::StrCat(world.experience(), " / ", world.next_level()));
  number(Tr("Gold"), absl::StrCat(bag.gold()));
}

void CharacterScreen::DrawWorth(const MenuPage& page, const Figure& you,
                                const protocol::Inventory& bag) const {
  const Worth worth =
      WorthOf(items_, skills_, static_cast<int>(you.level), bag);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const Fonts& fonts = GetFonts();
  const float column = Ui(146.0f);
  const float row = Ui(94.0f);
  const float top =
      page.max.y - (worth.swings.empty() ? 1.0f : 2.0f) * row - Ui(6.0f);
  int shown = 0;
  const auto large = [&](const std::string& value, const std::string& name) {
    const ImVec2 at{page.min.x + static_cast<float>(shown % 3) * column,
                    top + static_cast<float>(shown / 3) * row};
    ++shown;
    const float tall =
        looks::Say(draw, fonts.number, Ui(38.0f), at, looks::kChalk, value);
    looks::Say(draw, fonts.text, Ui(16.0f), {at.x, at.y + tall - Ui(2.0f)},
               looks::kAsh, name, column - Ui(14.0f));
  };
  const auto tenth = [](float value) { return absl::StrFormat("%.1f", value); };
  if (!worth.swings.empty()) {
    const auto [least, most] = std::ranges::minmax(worth.swings);
    large(least == most ? absl::StrCat(least) : absl::StrCat(least, "–", most),
          Tr("damage a swing"));
    large(tenth(worth.damage_a_second), Tr("damage a second"));
    large(tenth(worth.reach), Tr("meters of reach"));
  }
  large(absl::StrCat(worth.armour), Tr("armour"));
  large(absl::StrCat("+", worth.health), Tr("health from gear"));
  large(tenth(worth.runs), worth.rides ? Tr("meters a second, riding")
                                       : Tr("meters a second, running"));
}

std::optional<protocol::ItemAction> CharacterScreen::BuildGear(
    const MenuPage& page, const protocol::Inventory& bag) const {
  std::optional<protocol::ItemAction> action;
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const Fonts& fonts = GetFonts();
  const float wide = Ui(page.small ? 330.0f : 500.0f);
  const float left = page.max.x - wide;
  const float side = Ui(page.small ? 40.0f : 58.0f);
  const float step = side + Ui(page.small ? 5.0f : 9.0f);
  constexpr std::size_t kSlots = kLeft.size() + kRight.size();
  // Two columns on a phone, without the names.
  const std::size_t rows = page.small ? 5 : kSlots;
  for (std::size_t i = 0; i < kSlots; ++i) {
    const items::Slot slot =
        i < kLeft.size() ? kLeft[i] : kRight[i - kLeft.size()];
    const ImVec2 at{
        left + static_cast<float>(i / rows) * wide / 2.0f,
        page.min.y + Ui(6.0f) + static_cast<float>(i % rows) * step};
    ImGui::SetCursorScreenPos(at);
    if (std::optional<protocol::ItemAction> done =
            ItemSlot(items_, bag, Worn(slot), side)) {
      action = std::move(done);
    }
    const auto worn = bag.worn().find(slot);
    const auto item = worn != bag.worn().end()
                          ? items_.by_id.find(worn->second.item())
                          : items_.by_id.end();
    const bool empty = item == items_.by_id.end();
    const float text = at.x + side + Ui(16.0f);
    if (page.small) {
      looks::Say(draw, fonts.text, Ui(16.0f),
                 {text - Ui(6.0f), at.y + Ui(10.0f)},
                 empty ? looks::kDust : looks::kChalk, NameOf(slot),
                 wide / 2.0f - side - Ui(16.0f));
      continue;
    }
    looks::Say(draw, fonts.text, Ui(15.0f), {text, at.y + Ui(6.0f)},
               looks::kAsh, NameOf(slot));
    looks::Say(draw, empty ? fonts.text : fonts.bold, Ui(21.0f),
               {text, at.y + Ui(25.0f)}, empty ? looks::kDust : looks::kChalk,
               empty ? Tr("Empty") : NameOf(item->second));
  }

  float y = page.min.y + Ui(6.0f) + static_cast<float>(rows) * step +
            Ui(page.small ? 4.0f : 18.0f);
  looks::Say(draw, fonts.text, Ui(16.0f), {left, y}, looks::kAsh,
             Tr("In your bag, to wear"));
  y += Ui(26.0f);
  ImGui::SetCursorScreenPos({left, y});
  const float gap = Ui(6.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
  ImGui::BeginChild("##to wear", {wide + Ui(10.0f), page.max.y - y});
  const std::map<uint32_t, items::Stack> ordered(bag.bag().begin(),
                                                 bag.bag().end());
  const int across = std::max(1, static_cast<int>((wide + gap) / (side + gap)));
  int shown = 0;
  for (const auto& [slot, stack] : ordered) {
    const auto item = items_.by_id.find(stack.item());
    if (item == items_.by_id.end() || !item->second.has_equip()) {
      continue;
    }
    if (shown++ % across != 0) {
      ImGui::SameLine();
    }
    if (std::optional<protocol::ItemAction> done =
            ItemSlot(items_, bag, InBag(slot), side)) {
      action = std::move(done);
    }
  }
  if (shown == 0) {
    looks::Say(ImGui::GetWindowDrawList(), fonts.text, Ui(18.0f),
               ImGui::GetCursorScreenPos(), looks::kDust,
               Tr("What can be worn shows here."));
  }
  ImGui::EndChild();
  ImGui::PopStyleVar();
  return action;
}

std::optional<protocol::ItemAction> CharacterScreen::Build(
    const std::vector<Figure>& figures, const protocol::World& world,
    const protocol::Inventory& bag) {
  if (!visible_) {
    return std::nullopt;
  }
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end() || you->level == 0) {
    return std::nullopt;
  }
  std::optional<protocol::ItemAction> action;
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x * 0.3f, display.y * 0.5f},
                          ImGuiCond_FirstUseEver, {0.5f, 0.5f});
  if (BeginPanel("Character", &visible_,
                 ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoSavedSettings)) {
    const float slot = Ui(kSlot);
    const float gap = Ui(kGap);
    const ImVec2 stage = Ui(kStage);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImDrawList* draw = ImGui::GetWindowDrawList();

    const ImVec2 stage_min{origin.x + slot + gap, origin.y};
    const ImVec2 stage_max{stage_min.x + stage.x, stage_min.y + stage.y};
    // OpenGL keeps the rows bottom up, and the UVs turn the picture over.
    const ImTextureID picture =
        looks::Drawn()
            ? looks::Printed(preview_.texture(),
                             {.tint = 1.0f, .line = 0.007f, .gap = 0.026f}, 1)
            : static_cast<ImTextureID>(preview_.texture().id);
    draw->AddImage(picture, stage_min, stage_max, {0.0f, 1.0f}, {1.0f, 0.0f});

    const auto slots = [&](auto column, float x) {
      for (std::size_t i = 0; i < column.size(); ++i) {
        ImGui::SetCursorScreenPos(
            {x, origin.y + static_cast<float>(i) * (slot + gap)});
        if (std::optional<protocol::ItemAction> done =
                ItemSlot(items_, bag, Worn(column[i]), slot)) {
          action = std::move(done);
        }
      }
    };
    slots(kLeft, origin.x);
    slots(kRight, stage_max.x + gap);

    const float width = stage_max.x + gap + slot - origin.x;
    const float bars = stage_max.y + gap;
    const std::string health =
        absl::Substitute(Tr("Health $0 / $1"), you->health, you->max_health);
    DrawBar(draw, {origin.x, bars}, {origin.x + width, bars + Ui(18.0f)},
            you->max_health > 0
                ? static_cast<float>(you->health) / you->max_health
                : 0.0f,
            colors::kHealth, colors::kHealthDark, health.c_str());
    const std::string experience = absl::Substitute(
        Tr("Experience $0 / $1"), world.experience(), world.next_level());
    DrawBar(draw, {origin.x, bars + Ui(24.0f)},
            {origin.x + width, bars + Ui(42.0f)},
            world.next_level() > 0 ? static_cast<float>(world.experience()) /
                                         static_cast<float>(world.next_level())
                                   : 0.0f,
            colors::kGoldDark, IM_COL32(90, 58, 10, 255), experience.c_str());
    const auto faction = factions_.find(you->faction);
    const bool sworn = faction != factions_.end();
    if (sworn) {
      const Color color = GetColor(faction->second.color());
      const ImU32 shown = IM_COL32(color.r, color.g, color.b, 255);
      const float top = bars + Ui(50.0f);
      DrawDiamond(draw, {origin.x + Ui(5.0f), top + Ui(8.0f)}, Ui(5.0f), shown,
                  colors::kNight);
      DrawShadowedText(draw, GetFonts().bold, Ui(14.0f),
                       {origin.x + Ui(16.0f), top}, shown,
                       NameOf(faction->second));
    }
    ImGui::SetCursorScreenPos({origin.x, bars + Ui(42.0f)});
    ImGui::Dummy({width, sworn ? Ui(28.0f) : Ui(4.0f)});
  }
  EndPanel();
  return action;
}

}  // namespace nanommo
