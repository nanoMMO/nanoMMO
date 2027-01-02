#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/scenery/atmosphere.h"
#include "client/ui/game_menu.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/headpiece.h"
#include "client/ui/looks/pages.h"
#include "client/ui/quest_window.h"
#include "client/ui/theme.h"
#include "common/content/quests.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

looks::Scene::Land PictureOf(int land) {
  return Lands()[land].dungeon              ? looks::Scene::Land::kVault
         : Lands()[land].battle             ? looks::Scene::Land::kColonnade
         : LookOf(land).sea.emission > 0.0f ? looks::Scene::Land::kVolcano
                                            : looks::Scene::Land::kHills;
}

looks::Scene SceneOf(const Content& content, uint32_t id,
                     const quests::Quest& quest) {
  looks::Scene scene{.seed = id, .count = GoalOf(quest)};
  if (!quest.meet().empty()) {
    scene.land = looks::Scene::Land::kTown;
    scene.quarry = "chat";
    return scene;
  }
  if (!quest.visit().empty()) {
    scene.land = PictureOf(LandNamed(quest.visit(0).land()));
    scene.quarry = "map";
    return scene;
  }
  const uint32_t monster = quest.kill().monster();
  const auto home = [&](const auto& places) {
    const auto found = std::ranges::find_if(
        places,
        [monster](const auto& place) { return place.kind() == monster; });
    return found != places.end() ? LandNamed(found->land()) : -1;
  };
  int land = home(content.monsters.camps);
  land = land >= 0 ? land : home(content.monsters.spawns);
  if (land >= 0) {
    scene.land = PictureOf(land);
  }
  if (const auto kind = content.monsters.kinds.find(monster);
      kind != content.monsters.kinds.end()) {
    const std::string& body = kind->second.look().body();
    scene.quarry = body == "skeleton" ? "skull"
                   : kind->second.look().spider() || body.contains("spider")
                       ? "spider"
                       : "claws";
  }
  return scene;
}

std::string Hunted(const Content& content, const quests::Kill& kill) {
  const auto kind = content.monsters.kinds.find(kill.monster());
  return kind != content.monsters.kinds.end()
             ? NameOf(kind->second, kill.count())
             : absl::Substitute(TrN("$0 monster", "$0 monsters", kill.count()),
                                kill.count());
}

/// The next step of a quest in progress, for the row in the list.
std::string NextStep(const Content& content, const quests::Quest& quest,
                     uint32_t saved) {
  if (Finished(quest, saved)) {
    return GoBackText(content, quest);
  }
  return quest.has_kill()
             ? absl::StrCat(saved, " / ", Hunted(content, quest.kill()))
             : ProgressText(quest, saved);
}

/// Lists the people or the places of a quest, ticked once met or visited.
/// Returns the height.
float DrawSteps(ImDrawList* draw, const Content& content,
                const quests::Quest& quest, std::optional<uint32_t> saved,
                ImVec2 at, float wide) {
  const Fonts& fonts = GetFonts();
  const float side = Ui(18.0f);
  float y = at.y;
  const bool people = !quest.meet().empty();
  const std::vector<int> left = !saved   ? std::vector<int>{}
                                : people ? Waiting(quest, *saved)
                                         : Unvisited(quest, *saved);
  for (int i = 0; std::cmp_less(i, GoalOf(quest)); ++i) {
    const bool met = !saved || (*saved >> i & 1u) != 0;
    const bool open = std::ranges::contains(left, i);
    if (met) {
      looks::GlyphOver(draw, 0xf00c, {at.x + side / 2.0f, y + Ui(14.0f)}, side,
                       looks::kOchre);
    } else if (open) {
      looks::CutOver(draw, people ? "chat" : "map",
                     {at.x + side / 2.0f, y + Ui(14.0f)}, side, looks::kOchre,
                     looks::kSoot);
    }
    y += looks::Say(draw, fonts.text, Ui(20.0f), {at.x + side + Ui(12.0f), y},
                    open && !met ? looks::kChalk : looks::kDust,
                    people ? PersonOf(content, quest, quest.meet(i))
                           : PlaceWithLand(quest, quest.visit(i)),
                    wide - side - Ui(12.0f)) +
         Ui(6.0f);
  }
  return y - at.y;
}

}  // namespace

std::optional<protocol::Input> QuestLog::BuildPage(
    const MenuPage& page, const protocol::Quests& yours, int land) {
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
  return BuildPicked(rest, yours, land);
}

void QuestLog::BuildList(const MenuPage& page, float wide,
                         const protocol::Quests& yours) {
  const Fonts& fonts = GetFonts();
  const float nick = Ui(24.0f);
  ImGui::SetCursorScreenPos({page.min.x - nick, page.min.y});
  ImGui::BeginChild("##list", {wide + nick, page.tall()},
                    ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollbar);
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
    looks::Say(draw, fonts.title, Ui(33.0f), {at.x, at.y + Ui(2.0f)},
               picked || here.hovered ? looks::kChalk : looks::kAsh,
               NameOf(quest->second));
    const bool ready = Finished(quest->second, kills);
    looks::Say(draw, fonts.text, Ui(16.0f), {at.x, at.y + Ui(38.0f)},
               ready ? looks::kOchre : looks::kDust,
               NextStep(content_, quest->second, kills));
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
  looks::ShowMore();
  ImGui::EndChild();
}

std::optional<protocol::Input> QuestLog::BuildPicked(
    const MenuPage& page, const protocol::Quests& yours, int land) {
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
  ImGui::BeginChild("##picked", {page.wide(), page.tall()},
                    ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollbar);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  const float left = origin.x;
  float y = origin.y;
  const float read = std::min(Ui(760.0f), page.wide() - Ui(12.0f));
  const float edge = Ui(3.0f);
  const float tall = Ui(page.small ? 142.0f : 262.0f);
  looks::DrawScene(draw, {left + edge, y + edge}, {left + read, y + tall},
                   SceneOf(content_, picked_, quest));
  y += tall + Ui(page.small ? 10.0f : 28.0f);
  y += looks::Say(draw, fonts.title, Ui(page.small ? 38.0f : 60.0f), {left, y},
                  looks::kChalk, NameOf(quest), page.wide());
  y += looks::Say(draw, fonts.text, Ui(18.0f), {left, y}, looks::kAsh,
                  absl::Substitute(Tr("From $0"), giver));
  y += Ui(page.small ? 12.0f : 24.0f);
  y += looks::DrawStory(draw, {left, y}, read, TextOf(quest));
  y += Ui(page.small ? 34.0f : 32.0f);

  const uint32_t wanted = std::max(GoalOf(quest), 1u);
  const float number = Ui(page.small ? 34.0f : 48.0f);
  const float label = Ui(17.0f);
  const float under = y + number * 1.08f;
  const std::string count =
      on ? absl::StrCat(std::min(ReachedOf(quest, kills->second), wanted),
                        " / ", wanted)
         : absl::StrCat(wanted);
  const float reward =
      left + std::max(looks::Extent(fonts.number, number, count).x + Ui(80.0f),
                      Ui(page.small ? 170.0f : 290.0f));
  looks::Say(draw, fonts.number, number, {left, y}, looks::kChalk, count);
  looks::Say(draw, fonts.text, label, {left, under}, looks::kAsh,
             GoalText(content_, quest));
  looks::Say(draw, fonts.number, number, {reward, y}, looks::kChalk,
             absl::StrCat(quest.experience()));
  looks::Say(draw, fonts.text, label, {reward, under}, looks::kAsh,
             Tr("Experience"));
  float x = reward + Ui(page.small ? 130.0f : 220.0f);
  if (quest.gold() > 0) {
    const std::string gold = absl::StrCat(quest.gold());
    looks::Say(draw, fonts.number, number, {x, y}, looks::kChalk, gold);
    looks::Say(draw, fonts.text, label, {x, under}, looks::kAsh, Tr("Aurei"));
    x += looks::Extent(fonts.number, number, gold).x +
         Ui(page.small ? 40.0f : 80.0f);
  }
  const float side = Ui(page.small ? 62.0f : 92.0f);
  for (const quests::Prize& prize : quest.prizes()) {
    const auto item = content_.items.by_id.find(prize.item());
    if (item == content_.items.by_id.end()) {
      continue;
    }
    looks::DrawItemTile(draw, {x, under - side}, {x + side, under - Ui(6.0f)},
                        prize.item());
    const std::string name =
        prize.count() > 1 ? absl::Substitute(Tr("$0 x$1"), NameOf(item->second),
                                             prize.count())
                          : NameOf(item->second);
    const float letters = Ui(24.0f);
    looks::Say(draw, fonts.title, letters, {x, under - Ui(4.0f)}, looks::kAsh,
               name);
    x +=
        std::max(side, looks::Extent(fonts.title, letters, name).x) + Ui(34.0f);
  }
  y = under + Ui(page.small ? 40.0f : 56.0f);
  if (!quest.has_kill()) {
    y += DrawSteps(draw, content_, quest,
                   on ? std::optional(kills->second) : std::nullopt, {left, y},
                   read) +
         Ui(page.small ? 14.0f : 22.0f);
  }

  std::optional<protocol::Input> ask;
  if (!on) {
    y += looks::Say(draw, fonts.text, Ui(19.0f), {left, y}, looks::kDust,
                    Tr("Turned in.")) +
         Ui(18.0f);
    ImGui::SetCursorScreenPos({left, y});
    if (const uint32_t watched = WatchedOf(content_, picked_, yours, land);
        watched != 0 && GameButton("Watch again", Ui(170.0f))) {
      replay_ = watched;
    }
  } else {
    if (Finished(quest, kills->second)) {
      y += looks::Say(draw, fonts.bold, Ui(22.0f), {left, y}, looks::kOchre,
                      GoBackText(content_, quest)) +
           Ui(18.0f);
    }
    ImGui::SetCursorScreenPos({left, y});
    if (!giving_up_) {
      giving_up_ = GameButton("Give up", Ui(150.0f));
    } else {
      y += looks::Say(draw, fonts.text, Ui(19.0f), {left, y}, looks::kChalk,
                      absl::Substitute(
                          quest.has_kill()
                              ? Tr("Give up $0? What you've killed for it goes "
                                   "too.")
                          : quest.meet().empty()
                              ? Tr("Give up $0? You'd have to visit the places "
                                   "again.")
                              : Tr("Give up $0? You'd have to meet everyone "
                                   "again."),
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
  looks::ShowMore();
  ImGui::EndChild();
  return ask;
}

}  // namespace nanommo
