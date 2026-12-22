// The quests as a tab of the game menu.

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/figures/item_previews.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/game_menu.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/modern.h"
#include "client/ui/looks/pages.h"
#include "client/ui/quest_window.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

const char* GiverOf(const Content& content, const quests::Quest& quest) {
  const auto giver = content.npcs.kinds.find(quest.giver());
  return giver != content.npcs.kinds.end() ? NameOf(giver->second)
                                           : Tr("someone");
}

std::string Hunted(const Content& content, const quests::Kill& kill) {
  const auto kind = content.monsters.kinds.find(kill.monster());
  return kind != content.monsters.kinds.end()
             ? NameOf(kind->second, kill.count())
             : absl::Substitute(TrN("$0 monster", "$0 monsters", kill.count()),
                                kill.count());
}

}  // namespace

std::optional<protocol::Input> QuestLog::BuildPage(
    const MenuPage& page, const protocol::Quests& yours) {
  if (!yours.on().contains(picked_) &&
      std::ranges::find(yours.done(), picked_) == yours.done().end()) {
    picked_ = 0;
    for (const auto& [id, kills] : yours.on()) {
      picked_ = picked_ == 0 ? id : std::min(picked_, id);
    }
    giving_up_ = false;
  }
  const float wide = page.wide() * (page.small ? 0.34f : 0.27f);
  BuildList(page, wide, yours);
  MenuPage rest = page;
  rest.min.x += page.wide() * (page.small ? 0.4f : 0.36f);
  return BuildPicked(rest, yours);
}

void QuestLog::BuildList(const MenuPage& page, float wide,
                         const protocol::Quests& yours) {
  const Fonts& fonts = GetFonts();
  const float nick = Ui(24.0f);
  ImGui::SetCursorScreenPos({page.min.x - nick, page.min.y});
  ImGui::BeginChild("##list", {wide + nick, page.tall()});
  ImDrawList* draw = ImGui::GetWindowDrawList();
  ImVec2 at = ImGui::GetCursorScreenPos();
  at.x += nick;
  const std::map<uint32_t, uint32_t> on(yours.on().begin(), yours.on().end());
  const float row = Ui(page.small ? 58.0f : 72.0f);
  for (const auto& [id, kills] : on) {
    const auto quest = content_.quests.find(id);
    if (quest == content_.quests.end()) {
      continue;
    }
    const bool picked = picked_ == id;
    ImGui::PushID(static_cast<int>(id));
    const looks::PageRow here = looks::Row("##quest", at, {wide, row}, picked);
    ImGui::PopID();
    if (here.clicked) {
      picked_ = id;
      giving_up_ = false;
    }
    looks::Say(draw, picked ? fonts.bold : fonts.text, Ui(24.0f),
               {at.x, at.y + Ui(8.0f)},
               picked || here.hovered ? looks::kChalk : looks::kAsh,
               NameOf(quest->second));
    const uint32_t wanted = quest->second.kill().count();
    const bool ready = kills >= wanted;
    looks::Say(draw, fonts.text, Ui(16.0f), {at.x, at.y + Ui(38.0f)},
               ready ? looks::kVermilion : looks::kDust,
               ready ? absl::Substitute(Tr("Take it back to $0"),
                                        GiverOf(content_, quest->second))
                     : absl::StrCat(kills, " / ",
                                    Hunted(content_, quest->second.kill())));
    at.y += row;
  }
  if (on.empty()) {
    looks::Say(draw, fonts.text, Ui(21.0f), {at.x, at.y + Ui(8.0f)},
               looks::kAsh, Tr("None yet."));
    at.y += row;
  }
  if (!yours.done().empty()) {
    at.y += Ui(20.0f);
    looks::Say(draw, fonts.text, Ui(16.0f), at, looks::kAsh, Tr("Done"));
    at.y += Ui(28.0f);
  }
  const std::vector<uint32_t> done(yours.done().rbegin(), yours.done().rend());
  for (const uint32_t id : done) {
    const auto quest = content_.quests.find(id);
    if (quest == content_.quests.end()) {
      continue;
    }
    const float tall = Ui(34.0f);
    ImGui::PushID(static_cast<int>(id));
    const looks::PageRow here =
        looks::Row("##done", at, {wide, tall}, picked_ == id);
    ImGui::PopID();
    if (here.clicked) {
      picked_ = id;
      giving_up_ = false;
    }
    looks::Say(draw, fonts.text, Ui(19.0f), {at.x, at.y + Ui(5.0f)},
               picked_ == id || here.hovered ? looks::kChalk : looks::kDust,
               NameOf(quest->second));
    at.y += tall;
  }
  ImGui::SetCursorScreenPos(at);
  ImGui::Dummy({1.0f, 1.0f});
  ImGui::EndChild();
}

std::optional<protocol::Input> QuestLog::BuildPicked(
    const MenuPage& page, const protocol::Quests& yours) {
  const auto found = content_.quests.find(picked_);
  if (found == content_.quests.end()) {
    return std::nullopt;
  }
  const quests::Quest& quest = found->second;
  const Fonts& fonts = GetFonts();
  const char* giver = GiverOf(content_, quest);
  const auto kills = yours.on().find(picked_);
  const bool on = kills != yours.on().end();
  ImGui::SetCursorScreenPos(page.min);
  ImGui::BeginChild("##picked", {page.wide(), page.tall()});
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  const float left = origin.x;
  float y = origin.y;
  y += looks::Say(draw, fonts.title, Ui(page.small ? 36.0f : 60.0f), {left, y},
                  looks::kChalk, NameOf(quest), page.wide());
  y += looks::Say(draw, fonts.text, Ui(19.0f), {left, y + Ui(2.0f)},
                  looks::kAsh, absl::Substitute(Tr("From $0"), giver));
  y += Ui(page.small ? 14.0f : 34.0f);
  const float read = std::min(Ui(700.0f), page.wide());
  y += looks::Say(draw, fonts.read, Ui(page.small ? 19.0f : 22.0f), {left, y},
                  looks::kChalk, TextOf(quest), read);
  y += Ui(page.small ? 18.0f : 46.0f);

  const uint32_t wanted = std::max(quest.kill().count(), 1u);
  const float number = Ui(page.small ? 34.0f : 48.0f);
  const float label = Ui(17.0f);
  const float under = y + number * 1.08f;
  const std::string count =
      on ? absl::StrCat(std::min(kills->second, wanted), " / ", wanted)
         : absl::StrCat(wanted);
  const float reward =
      left + std::max(looks::Extent(fonts.title, number, count).x + Ui(80.0f),
                      Ui(page.small ? 170.0f : 290.0f));
  looks::Say(draw, fonts.title, number, {left, y}, looks::kChalk, count);
  looks::Say(draw, fonts.text, label, {left, under}, looks::kAsh,
             absl::Substitute(Tr("Kill $0"), Hunted(content_, quest.kill())));
  looks::Say(draw, fonts.title, number, {reward, y}, looks::kChalk,
             absl::StrCat(quest.experience()));
  looks::Say(draw, fonts.text, label, {reward, under}, looks::kAsh,
             Tr("Experience"));
  float x = reward + Ui(page.small ? 130.0f : 220.0f);
  const float side = Ui(page.small ? 62.0f : 92.0f);
  for (const quests::Prize& prize : quest.prizes()) {
    const auto item = content_.items.by_id.find(prize.item());
    if (item == content_.items.by_id.end()) {
      continue;
    }
    if (const std::optional<Texture2D> preview =
            ItemPreviews::Of(prize.item())) {
      looks::DrawItem(draw, {x, under - side}, {x + side, under}, *preview);
    }
    const std::string name =
        prize.count() > 1 ? absl::Substitute(Tr("$0 x$1"), NameOf(item->second),
                                             prize.count())
                          : NameOf(item->second);
    looks::Say(draw, fonts.text, label, {x, under}, looks::kAsh, name);
    x += std::max(side, looks::Extent(fonts.text, label, name).x) + Ui(34.0f);
  }
  y = under + Ui(page.small ? 40.0f : 76.0f);

  std::optional<protocol::Input> ask;
  if (!on) {
    looks::Say(draw, fonts.text, Ui(19.0f), {left, y}, looks::kDust,
               Tr("Turned in."));
    y += Ui(30.0f);
  } else {
    if (kills->second >= quest.kill().count()) {
      y += looks::Say(draw, fonts.bold, Ui(22.0f), {left, y}, looks::kVermilion,
                      absl::Substitute(Tr("Take it back to $0"), giver)) +
           Ui(18.0f);
    }
    ImGui::SetCursorScreenPos({left, y});
    if (!giving_up_) {
      giving_up_ = GameButton("Give up", Ui(150.0f));
    } else {
      y += looks::Say(draw, fonts.text, Ui(19.0f), {left, y}, looks::kChalk,
                      absl::Substitute(
                          Tr("Give up $0? What you've killed for it goes too."),
                          NameOf(quest)),
                      read) +
           Ui(12.0f);
      ImGui::SetCursorScreenPos({left, y});
      if (GameButton("Give up", Ui(150.0f), true)) {
        ask.emplace();
        ask->set_give_up(picked_);
        giving_up_ = false;
      }
      ImGui::SameLine();
      if (GameButton("Keep it", Ui(150.0f))) {
        giving_up_ = false;
      }
    }
  }
  ImGui::EndChild();
  return ask;
}

}  // namespace nanommo
