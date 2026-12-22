// The recipes as a tab of the game menu.

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/figures/item_previews.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/craft_window.h"
#include "client/ui/game_menu.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/modern.h"
#include "client/ui/theme.h"
#include "server/world/levels.h"

namespace nanommo {

namespace {

nanommo::Level LevelIn(const protocol::Quests& yours,
                       recipes::Profession profession) {
  const auto found = yours.professions().find(profession);
  return LevelFor(found != yours.professions().end() ? found->second : 0);
}

void DrawPicture(ImDrawList* draw, uint32_t item, ImVec2 at, float side,
                 bool turning) {
  std::optional<Texture2D> preview =
      turning ? ItemPreviews::Turning(item) : std::nullopt;
  if (!preview) {
    preview = ItemPreviews::Of(item);
  }
  if (preview) {
    draw->AddImage(static_cast<ImTextureID>(preview->id), at,
                   {at.x + side, at.y + side}, {0.0f, 1.0f}, {1.0f, 0.0f});
  }
}

}  // namespace

std::optional<protocol::CraftAction> CraftWindow::BuildPage(
    const MenuPage& page, const protocol::Inventory& bag,
    const protocol::Quests& yours, const protocol::Crafting& making) {
  const Fonts& fonts = GetFonts();
  const float wide = page.wide() * (page.small ? 0.34f : 0.27f);
  const float nick = Ui(24.0f);
  ImGui::SetCursorScreenPos({page.min.x - nick, page.min.y});
  ImGui::BeginChild("##recipes", {wide + nick, page.tall()});
  ImDrawList* draw = ImGui::GetWindowDrawList();
  ImVec2 at = ImGui::GetCursorScreenPos();
  at.x += nick;
  for (int each = recipes::Profession_MIN; each <= recipes::Profession_MAX;
       ++each) {
    const auto profession = static_cast<recipes::Profession>(each);
    std::vector<const recipes::Recipe*> listed;
    for (const auto& [id, recipe] : content_.recipes) {
      if (recipe.profession() == profession) {
        listed.push_back(&recipe);
      }
    }
    std::ranges::stable_sort(listed, {}, &recipes::Recipe::level);
    const nanommo::Level level = LevelIn(yours, profession);
    looks::Say(draw, fonts.bold, Ui(24.0f), at, looks::kChalk,
               NameOf(profession));
    looks::SayRight(draw, fonts.text, Ui(17.0f),
                    {at.x + wide - Ui(16.0f), at.y + Ui(6.0f)}, looks::kAsh,
                    absl::Substitute(Tr("Level $0"), level.number));
    const float line = at.y + Ui(35.0f);
    looks::Level(draw, {at.x, line}, {at.x + wide - Ui(16.0f), line + Ui(2.0f)},
                 static_cast<float>(level.experience) /
                     static_cast<float>(std::max<uint64_t>(level.next, 1)),
                 looks::kChalk);
    at.y += Ui(48.0f);
    for (const recipes::Recipe* recipe : listed) {
      picked_ = picked_ == 0 ? recipe->id() : picked_;
      const bool picked = picked_ == recipe->id();
      const float row = Ui(36.0f);
      ImGui::PushID(static_cast<int>(recipe->id()));
      const looks::PageRow here =
          looks::Row("##recipe", at, {wide, row}, picked);
      ImGui::PopID();
      if (here.clicked) {
        picked_ = recipe->id();
      }
      const bool makes = CanMake(*recipe, bag, level.number);
      looks::Say(draw, picked ? fonts.bold : fonts.text, Ui(20.0f),
                 {at.x, at.y + Ui(5.0f)},
                 picked || here.hovered ? looks::kChalk
                 : makes                ? looks::kAsh
                                        : looks::kDust,
                 NameOf(*recipe));
      at.y += row;
    }
    at.y += Ui(30.0f);
  }
  ImGui::SetCursorScreenPos(at);
  ImGui::Dummy({1.0f, 1.0f});
  ImGui::EndChild();
  MenuPage rest = page;
  rest.min.x += page.wide() * (page.small ? 0.4f : 0.36f);
  return BuildPicked(rest, bag, yours, making);
}

std::optional<protocol::CraftAction> CraftWindow::BuildPicked(
    const MenuPage& page, const protocol::Inventory& bag,
    const protocol::Quests& yours, const protocol::Crafting& making) const {
  const auto picked = content_.recipes.find(picked_);
  if (picked == content_.recipes.end()) {
    return std::nullopt;
  }
  const recipes::Recipe& recipe = picked->second;
  const Fonts& fonts = GetFonts();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const int level = LevelIn(yours, recipe.profession()).number;
  const auto name = [&](uint32_t id) {
    const auto item = content_.items.by_id.find(id);
    return std::string(item != content_.items.by_id.end() ? NameOf(item->second)
                                                          : "");
  };
  const float picture = page.small ? Ui(170.0f) : Ui(440.0f);
  DrawPicture(
      draw, recipe.output().item(),
      {page.max.x - picture, page.min.y + Ui(page.small ? 0.0f : 30.0f)},
      picture, true);
  const float left = page.min.x;
  float y = page.min.y;
  y += looks::Say(draw, fonts.title, Ui(page.small ? 34.0f : 60.0f), {left, y},
                  looks::kChalk, NameOf(recipe), page.wide() - picture * 0.8f);
  y +=
      looks::Say(draw, fonts.text, Ui(19.0f), {left, y + Ui(2.0f)}, looks::kAsh,
                 absl::Substitute(Tr("Makes $0 x$1, in $2 s"),
                                  name(recipe.output().item()),
                                  recipe.output().count(), recipe.seconds()));
  y += Ui(page.small ? 12.0f : 40.0f);
  const float side = Ui(page.small ? 40.0f : 64.0f);
  const float wide = Ui(page.small ? 280.0f : 440.0f);
  for (const recipes::ItemCount& input : recipe.inputs()) {
    const uint32_t have = HowMany(bag, input.item());
    const bool enough = have >= input.count();
    DrawPicture(draw, input.item(), {left, y}, side, false);
    const float middle = y + side / 2.0f;
    looks::Say(draw, fonts.text, Ui(21.0f),
               {left + side + Ui(16.0f), middle - Ui(14.0f)},
               enough ? looks::kChalk : looks::kAsh, name(input.item()));
    looks::SayRight(draw, fonts.bold, Ui(22.0f),
                    {left + wide, middle - Ui(14.0f)},
                    enough ? looks::kChalk : looks::kVermilion,
                    absl::StrCat(have, " / ", input.count()));
    y += side + Ui(page.small ? 4.0f : 10.0f);
    looks::Hairline(draw, {left, y - Ui(4.0f)}, {left + wide, y - Ui(4.0f)},
                    Faded(looks::kChalk, 0.18f));
  }
  y += Ui(page.small ? 8.0f : 26.0f);
  if (static_cast<int>(recipe.level()) > level) {
    y += looks::Say(draw, fonts.text, Ui(19.0f), {left, y}, looks::kVermilion,
                    absl::Substitute(Tr("From level $0"), recipe.level())) +
         Ui(12.0f);
  }
  std::optional<protocol::CraftAction> asked;
  ImGui::SetCursorScreenPos({left, y});
  if (making.recipe() == 0) {
    if (GameButton("Craft", Ui(200.0f), true, CanMake(recipe, bag, level))) {
      asked.emplace().set_start(picked_);
    }
    return asked;
  }
  if (GameButton("Stop", Ui(200.0f))) {
    asked.emplace().set_stop(true);
  }
  if (const auto now = content_.recipes.find(making.recipe());
      now != content_.recipes.end()) {
    const float from = left + Ui(230.0f);
    const float middle = y + Ui(kButtonHeight) / 2.0f;
    looks::Say(draw, fonts.text, Ui(17.0f), {from, middle - Ui(24.0f)},
               looks::kAsh, NameOf(now->second));
    looks::Level(draw, {from, middle + Ui(3.0f)},
                 {left + wide + Ui(120.0f), middle + Ui(8.0f)},
                 MadeShare(now->second, making.done()), looks::kChalk);
  }
  return asked;
}

}  // namespace nanommo
