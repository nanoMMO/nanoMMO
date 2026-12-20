#include "client/ui/craft_window.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/icon.h"
#include "client/ui/theme.h"
#include "server/world/levels.h"

namespace nanommo {

namespace {

// In points, at a scale of one: the bar's size, and how far its top is from
// the bottom of the screen, clear of the hotbar's two rows.
constexpr float kBarWidth = 300.0f;
constexpr float kBarHeight = 18.0f;
constexpr float kBarAbove = 200.0f;

constexpr ImVec4 kTitle{1.0f, 0.82f, 0.3f, 1.0f};
// What there's enough of, in green, and what there isn't, faint.
constexpr ImVec4 kEnough{0.49f, 0.84f, 0.44f, 1.0f};
constexpr ImVec4 kShort{0.56f, 0.48f, 0.44f, 1.0f};

// The item's icon and name, or a question mark for one the items file
// doesn't have.
std::string Named(const ItemTable& items, uint32_t id) {
  const auto item = items.by_id.find(id);
  if (item == items.by_id.end()) {
    return "?";
  }
  return absl::StrCat(Icon(item->second.look().icon()), "  ",
                      NameOf(item->second));
}

// Their level in the profession, from their experience in it.
Level LevelIn(const protocol::Quests& yours, recipes::Profession profession) {
  const auto found = yours.professions().find(profession);
  return LevelFor(found != yours.professions().end() ? found->second : 0);
}

// A thin bar of how far the level's come towards the next, with the numbers
// while the mouse is over it.
void DrawExperience(const Level& level) {
  const ImVec2 min = ImGui::GetCursorScreenPos();
  const ImVec2 size{ImGui::GetContentRegionAvail().x, Ui(6.0f)};
  const float share =
      static_cast<float>(level.experience) / static_cast<float>(level.next);
  DrawBar(ImGui::GetWindowDrawList(), min, {min.x + size.x, min.y + size.y},
          share, colors::kGold, colors::kGoldDark, nullptr);
  ImGui::Dummy({size.x, size.y + Ui(4.0f)});
  if (ImGui::IsItemHovered()) {
    ImGui::SetTooltip("%s", absl::Substitute(Tr("Experience: $0 / $1"),
                                             level.experience, level.next)
                                .c_str());
  }
}

}  // namespace

uint32_t HowMany(const protocol::Inventory& bag, uint32_t item) {
  uint32_t count = 0;
  for (const auto& [slot, stack] : bag.bag()) {
    if (stack.item() == item) {
      count += CountOf(stack);
    }
  }
  return count;
}

bool CanMake(const recipes::Recipe& recipe, const protocol::Inventory& bag,
             int level) {
  return level >= static_cast<int>(recipe.level()) &&
         std::ranges::all_of(
             recipe.inputs(), [&bag](const recipes::ItemCount& input) {
               return HowMany(bag, input.item()) >= input.count();
             });
}

float MadeShare(const recipes::Recipe& recipe, uint32_t done) {
  const float whole = 1000.0f * static_cast<float>(recipe.seconds());
  return whole > 0.0f ? std::min(static_cast<float>(done) / whole, 1.0f) : 1.0f;
}

std::optional<protocol::CraftAction> CraftWindow::Build(
    const protocol::Inventory& bag, const protocol::Quests& yours,
    const protocol::Crafting& making) {
  if (making.recipe() != 0) {
    DrawProgress(making);
  }
  if (!visible_) {
    return std::nullopt;
  }
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x / 2, display.y * 0.45f},
                          ImGuiCond_Appearing, {0.5f, 0.5f});
  // As big as it's made, between these, starting as tall as its list was.
  ImGui::SetNextWindowSize(Ui(ImVec2{540.0f, 440.0f}), ImGuiCond_Appearing);
  ImGui::SetNextWindowSizeConstraints(Ui(ImVec2{460.0f, 320.0f}),
                                      Ui(ImVec2{1000.0f, 900.0f}));
  BeginPanel("Crafting", &visible_, ImGuiWindowFlags_NoSavedSettings);
  std::optional<protocol::CraftAction> asked;
  ImGui::BeginChild("##recipes", {Ui(230.0f), 0.0f});
  for (int each = recipes::Profession_MIN; each <= recipes::Profession_MAX;
       ++each) {
    const auto profession = static_cast<recipes::Profession>(each);
    const Level level = LevelIn(yours, profession);
    ImGui::TextColored(kTitle, "%s", NameOf(profession));
    ImGui::SameLine();
    ImGui::TextUnformatted(
        absl::Substitute(Tr("Level $0"), level.number).c_str());
    DrawExperience(level);
    // Its recipes from the lowest level up, greyed above theirs.
    std::vector<const recipes::Recipe*> listed;
    for (const auto& [id, recipe] : content_.recipes) {
      if (recipe.profession() == profession) {
        listed.push_back(&recipe);
      }
    }
    std::ranges::stable_sort(listed, {}, &recipes::Recipe::level);
    for (const recipes::Recipe* recipe : listed) {
      if (picked_ == 0) {
        picked_ = recipe->id();
      }
      const bool above = static_cast<int>(recipe->level()) > level.number;
      ImGui::PushID(static_cast<int>(recipe->id()));
      if (SideTab("##recipe", nullptr, NameOf(*recipe), picked_ == recipe->id(),
                  above ? ImGui::ColorConvertFloat4ToU32(kShort) : 0, false)) {
        picked_ = recipe->id();
      }
      ImGui::PopID();
    }
  }
  ImGui::EndChild();
  DrawUpright(ImGui::GetWindowDrawList(),
              {ImGui::GetItemRectMax().x + Ui(8.0f), ImGui::GetItemRectMin().y},
              ImGui::GetItemRectSize().y);
  ImGui::SameLine(0.0f, Ui(16.0f));
  ImGui::BeginGroup();
  if (const auto picked = content_.recipes.find(picked_);
      picked != content_.recipes.end()) {
    const recipes::Recipe& recipe = picked->second;
    const int level = LevelIn(yours, recipe.profession()).number;
    ImGui::PushFont(GetFonts().title, 17.0f);
    ImGui::TextColored(kTitle, "%s", NameOf(recipe));
    ImGui::PopFont();
    for (const recipes::ItemCount& input : recipe.inputs()) {
      const uint32_t have = HowMany(bag, input.item());
      ImGui::TextColored(
          have >= input.count() ? kEnough : kShort, "%s  %u / %u",
          Named(content_.items, input.item()).c_str(), have, input.count());
    }
    ImGui::TextUnformatted(
        absl::Substitute(Tr("Makes $0 x$1, in $2 s"),
                         Named(content_.items, recipe.output().item()),
                         recipe.output().count(), recipe.seconds())
            .c_str());
    if (static_cast<int>(recipe.level()) > level) {
      ImGui::TextColored(
          kShort, "%s",
          absl::Substitute(Tr("From level $0"), recipe.level()).c_str());
    }
    ImGui::Spacing();
    if (GameButton("Craft", Ui(90.0f), true,
                   making.recipe() == 0 && CanMake(recipe, bag, level))) {
      asked.emplace();
      asked->set_start(picked_);
    }
  }
  // Moving stops it too, and so does this.
  if (making.recipe() != 0) {
    ImGui::SameLine();
  }
  if (making.recipe() != 0 && GameButton("Stop", Ui(90.0f))) {
    asked.emplace();
    asked->set_stop(true);
  }
  ImGui::EndGroup();
  EndPanel();
  return asked;
}

void CraftWindow::DrawProgress(const protocol::Crafting& making) const {
  const auto recipe = content_.recipes.find(making.recipe());
  if (recipe == content_.recipes.end()) {
    return;
  }
  const auto item = content_.items.by_id.find(recipe->second.output().item());
  const char* name =
      item != content_.items.by_id.end() ? NameOf(item->second) : "";
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  const float width = Ui(kBarWidth);
  const ImVec2 min{(display.x - width) / 2.0f, display.y - Ui(kBarAbove)};
  const ImVec2 max{min.x + width, min.y + Ui(kBarHeight)};
  // In a panel, as everything else on the screen is.
  const float around = Ui(10.0f);
  DrawPanel(draw, {min.x - around, min.y - around},
            {max.x + around, max.y + around});
  DrawBar(draw, min, max, MadeShare(recipe->second, making.done()),
          colors::kFlame, colors::kCrimson, name);
}

}  // namespace nanommo
