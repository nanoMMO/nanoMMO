#include "client/ui/quest_window.h"

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/icon.h"
#include "client/ui/item_previews.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/pages.h"
#include "client/ui/theme.h"
#include "common/content/cinematics.h"
#include "common/content/quests.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

std::string Monsters(const Content& content, const quests::Kill& kill) {
  const auto kind = content.monsters.kinds.find(kill.monster());
  if (kind == content.monsters.kinds.end()) {
    return absl::Substitute(TrN("$0 monster", "$0 monsters", kill.count()),
                            kill.count());
  }
  return NameOf(kind->second, kill.count());
}

std::string Experience(const quests::Quest& quest) {
  return absl::Substitute(
      TrN("$0 experience", "$0 experience", quest.experience()),
      quest.experience());
}

std::string PrizeName(const items::Item& item, uint32_t count) {
  // Translators: An item's name, and how many of it.
  return absl::Substitute(Tr("$0 x$1"), NameOf(item), count);
}

void DrawPrizes(const Content& content, const quests::Quest& quest) {
  if (quest.gold() > 0) {
    looks::DrawCoin();
    ImGui::TextUnformatted(absl::StrCat(quest.gold()).c_str());
  }
  const float side = Ui(48.0f);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  ImFont* font = GetFonts().title;
  const float size = Ui(28.0f);
  for (const quests::Prize& prize : quest.prizes()) {
    const auto item = content.items.by_id.find(prize.item());
    if (item == content.items.by_id.end()) {
      continue;
    }
    const std::string name = PrizeName(item->second, prize.count());
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const ImVec2 extent = looks::Extent(font, size, name);
    const float gap = Ui(8.0f);
    ImGui::Dummy({side + gap + extent.x, side});
    looks::DrawItemTile(draw, at, {at.x + side, at.y + side}, prize.item());
    looks::Write(draw, font, size,
                 {at.x + side + gap, at.y + (side - extent.y) / 2.0f},
                 looks::kInk, name);
  }
}

/// Names of the lands in which the giver takes the quest back.
std::vector<std::string> LandsOfGiver(const Content& content,
                                      const quests::Quest& quest) {
  std::vector<std::string> lands;
  for (const npcs::Spawn& spawn : content.npcs.spawns) {
    if (spawn.kind() == quest.giver() && TakesPlaceIn(quest, spawn.land())) {
      lands.push_back(spawn.land());
    }
  }
  return lands;
}

void DrawGoal(const Content& content, const quests::Quest& quest,
              std::optional<uint32_t> saved) {
  const uint32_t wanted = std::max(GoalOf(quest), 1u);
  const uint32_t reached =
      saved ? std::min(ReachedOf(quest, *saved), wanted) : 0;
  const std::string ask = GoalText(content, quest);
  ImGui::TextUnformatted(
      saved ? absl::StrCat(ask, "  ", reached, " / ", wanted).c_str()
            : ask.c_str());
}

bool ToTurnIn(const Content& content, uint32_t quest,
              const protocol::Quests& yours) {
  const auto on = yours.on().find(quest);
  return on != yours.on().end() &&
         Finished(content.quests.at(quest), on->second);
}

std::vector<std::string> LinesNow(const npcs::Kind& kind,
                                  const protocol::Quests& yours) {
  const std::set<std::string> flags(yours.flags().begin(), yours.flags().end());
  std::vector<std::string> lines;
  for (const npcs::Line& line : kind.lines()) {
    if (Meets(flags, line.needs(), line.unless())) {
      lines.emplace_back(TextOf(kind, line));
    }
  }
  return lines;
}

void DrawQuest(const Content& content, const quests::Quest& quest,
               std::optional<uint32_t> saved) {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const float width = ImGui::GetContentRegionAvail().x;
  ImGui::PushFont(GetFonts().title, 30.0f);
  ImGui::TextWrapped("%s", NameOf(quest));
  ImGui::PopFont();
  ImGui::Spacing();
  const char* words =
      saved && Finished(quest, *saved) ? ThanksOf(quest) : TextOf(quest);
  ImGui::Dummy({width, looks::DrawStory(draw, ImGui::GetCursorScreenPos(),
                                        width, words)});
  ImGui::Spacing();
  ImGui::PushFont(GetFonts().text, 20.0f);
  DrawGoal(content, quest, saved);
  ImGui::TextUnformatted(Experience(quest).c_str());
  DrawPrizes(content, quest);
  ImGui::PopFont();
}

}  // namespace

void QuestWindow::Open(uint32_t npc, uint32_t kind, std::string name,
                       std::vector<uint32_t> quests, bool trades) {
  npc_ = npc;
  kind_ = kind;
  name_ = std::move(name);
  quests_ = std::move(quests);
  trades_ = trades;
  answered_to_.reset();
}

std::optional<protocol::Input> QuestWindow::Build(
    const Company& company, const protocol::Quests& yours) {
  if (!npc_) {
    return std::nullopt;
  }
  if (WalkedAway(company, *npc_)) {
    npc_.reset();
    return std::nullopt;
  }
  const npcs::Kind& kind = content_.npcs.kinds.at(kind_);
  const std::vector<std::string> lines = LinesNow(kind, yours);
  const std::vector<uint32_t> quests = QuestsInOrder(content_, quests_, yours);
  const auto done = std::ranges::find_if(quests, [&](uint32_t id) {
    return std::ranges::contains(yours.done(), id);
  });
  const std::ranges::subrange asked(quests.begin(), done);
  const auto waits = [&](uint32_t id) {
    return !yours.on().contains(id) || ToTurnIn(content_, id, yours);
  };
  if (answered_to_ == lines && std::ranges::none_of(asked, waits)) {
    npc_.reset();
    return std::nullopt;
  }
  bool open = true;
  BeginMeeting(company, *npc_, name_, Ui(400.0f), &open);
  std::optional<protocol::Input> ask;
  for (const std::string& line : SaidFirst(content_, kind_, quests, yours)) {
    SpokenText(line);
    ImGui::Spacing();
  }
  if (lines.empty() && asked.empty() && done != quests.end()) {
    SpokenText(ThanksOf(content_.quests.at(quests.back())));
    ImGui::Spacing();
  }
  // The first button takes the key.
  bool keyed = false;
  const auto answer = [&](const char* label) {
    return std::exchange(keyed, true) ? GameButton(label, 0.0f, true)
                                      : AnswerButton(company, label);
  };
  bool button = false;
  for (const uint32_t id : asked) {
    const quests::Quest& quest = content_.quests.at(id);
    const auto on = yours.on().find(id);
    if (id != quests.front()) {
      ImGui::Spacing();
    }
    ImGui::PushID(static_cast<int>(id));
    DrawQuest(
        content_, quest,
        on == yours.on().end() ? std::nullopt : std::optional(on->second));
    ImGui::Spacing();
    if (on == yours.on().end()) {
      if (answer(N_("Take the quest"))) {
        ask.emplace();
        ask->mutable_take()->set_npc(*npc_);
        ask->mutable_take()->set_quest(id);
      }
    } else if (Finished(quest, on->second) && answer(N_("Turn it in"))) {
      ask.emplace();
      ask->mutable_turn_in()->set_npc(*npc_);
      ask->mutable_turn_in()->set_quest(id);
    }
    button = waits(id);
    ImGui::PopID();
  }
  if (trades_) {
    if (button) {
      ImGui::SameLine();
    }
    if (keyed ? GameButton("What else?") : answer("What else?")) {
      more_ = npc_;
      open = false;
    }
  }
  if (!keyed && answer(N_("Thank you"))) {
    open = false;
  }
  if (ask) {
    answered_to_ = lines;
  }
  EndPanel();
  if (!open) {
    npc_.reset();
  }
  return ask;
}

uint32_t WatchedOf(const Content& content, uint32_t quest,
                   const protocol::Quests& yours, int land) {
  for (const auto& [id, cinematic] : content.cinematics) {
    const bool of = cinematic.taken() == quest ||
                    cinematic.reached() == quest || cinematic.done() == quest;
    if (of && cinematic.land() == Lands()[land].name &&
        std::ranges::contains(yours.flags(), WatchedFlag(id))) {
      return id;
    }
  }
  return 0;
}

std::vector<uint32_t> QuestsInOrder(const Content& content,
                                    const std::vector<uint32_t>& quests,
                                    const protocol::Quests& yours) {
  enum class State { kToTurnIn, kNew, kUnderWay, kDone };
  const std::set<std::string> flags(yours.flags().begin(), yours.flags().end());
  std::vector<std::pair<State, uint32_t>> shown;
  for (const uint32_t id : quests) {
    const quests::Quest& quest = content.quests.at(id);
    if (std::ranges::contains(yours.done(), id)) {
      shown.emplace_back(State::kDone, id);
    } else if (const auto on = yours.on().find(id); on != yours.on().end()) {
      shown.emplace_back(
          Finished(quest, on->second) ? State::kToTurnIn : State::kUnderWay,
          id);
    } else if (Meets(flags, quest.needs(), quest.unless())) {
      shown.emplace_back(State::kNew, id);
    }
  }
  std::ranges::stable_sort(shown, {}, &std::pair<State, uint32_t>::first);
  std::vector<uint32_t> ordered;
  ordered.reserve(shown.size());
  for (const auto& [state, id] : shown) {
    ordered.push_back(id);
  }
  return ordered;
}

std::vector<std::string> SaidFirst(const Content& content, uint32_t kind,
                                   const std::vector<uint32_t>& quests,
                                   const protocol::Quests& yours) {
  if (!quests.empty() && ToTurnIn(content, quests.front(), yours)) {
    return {};
  }
  return LinesNow(content.npcs.kinds.at(kind), yours);
}

std::string GoalText(const Content& content, const quests::Quest& quest) {
  if (quest.has_kill()) {
    return absl::Substitute(Tr("Kill $0"), Monsters(content, quest.kill()));
  }
  if (!quest.visit().empty()) {
    return absl::Substitute(
        TrN("Visit $0 place", "Visit $0 places", quest.visit_size()),
        quest.visit_size());
  }
  return absl::Substitute(
      TrN("Meet $0 person", "Meet $0 people", quest.meet_size()),
      quest.meet_size());
}

std::string ProgressText(const quests::Quest& quest, uint32_t saved) {
  return absl::Substitute(
      quest.meet().empty() ? Tr("$0 of $1 visited") : Tr("$0 of $1 met"),
      ReachedOf(quest, saved), GoalOf(quest));
}

std::string GoBackText(const Content& content, const quests::Quest& quest) {
  return absl::Substitute(Tr("Go back to the $0"), GiverOf(content, quest));
}

std::vector<TrackerLine> TrackerLines(const Content& content,
                                      const protocol::Quests& yours, int land,
                                      bool single) {
  using Kind = TrackerLine::Kind;
  std::vector<std::pair<const quests::Quest*, uint32_t>> on;
  for (const auto& [id, saved] : yours.on()) {
    if (const auto quest = content.quests.find(id);
        quest != content.quests.end()) {
      on.emplace_back(&quest->second, saved);
    }
  }
  std::ranges::sort(on, {}, [](const auto& one) {
    return std::pair(!one.first->starts(), one.first->id());
  });
  if (single && on.size() > 1) {
    on.resize(1);
  }
  std::vector<TrackerLine> lines;
  // Names the first one for a player in none of them.
  const auto in_one_of = [&](const std::vector<std::string>& lands) {
    if (!lands.empty() && !std::ranges::contains(lands, Lands()[land].name)) {
      lines.push_back(
          {Kind::kLeft,
           absl::Substitute(Tr("In the $0"), Tr("land", lands[0].c_str()))});
    }
  };
  for (const auto& [quest, saved] : on) {
    lines.push_back({Kind::kTitle, NameOf(*quest)});
    if (Finished(*quest, saved)) {
      lines.push_back({Kind::kDone, GoBackText(content, *quest)});
      in_one_of(LandsOfGiver(content, *quest));
    } else if (quest->has_kill()) {
      lines.push_back(
          {Kind::kLeft,
           absl::StrCat(saved, " / ", Monsters(content, quest->kill()))});
      in_one_of(LandsOf(content.monsters, quest->kill().monster()));
    } else if (!TakesPlaceIn(*quest, Lands()[land].name)) {
      in_one_of({quest->land()});
    } else {
      for (const int meet : Waiting(*quest, saved)) {
        lines.push_back(
            {Kind::kPerson, PersonOf(content, *quest, quest->meet(meet))});
      }
      for (const int index : Unvisited(*quest, saved)) {
        const quests::Visit& visit = quest->visit(index);
        lines.push_back({Kind::kPlace, visit.land() == Lands()[land].name
                                           ? PlaceOf(*quest, visit)
                                           : PlaceWithLand(*quest, visit)});
      }
    }
  }
  return lines;
}

std::vector<Place> PlacesToVisit(const Content& content,
                                 const protocol::Quests& yours, int land) {
  const Place& middle = Lands()[land].middle;
  std::vector<Place> places;
  for (const auto& [id, saved] : yours.on()) {
    const auto quest = content.quests.find(id);
    if (quest == content.quests.end()) {
      continue;
    }
    for (const int index : Unvisited(quest->second, saved)) {
      const quests::Visit& visit = quest->second.visit(index);
      if (visit.land() == Lands()[land].name) {
        places.push_back(
            {.x = middle.x + visit.x(), .z = middle.z + visit.z()});
      }
    }
  }
  return places;
}

void MarkQuestGivers(std::vector<Figure>& figures, const Content& content,
                     const protocol::Quests& yours) {
  const std::set<std::string> flags(yours.flags().begin(), yours.flags().end());
  for (Figure& figure : figures) {
    figure.mark = 0;
    for (const uint32_t id : figure.quests) {
      const quests::Quest& quest = content.quests.at(id);
      const auto on = yours.on().find(id);
      if (on != yours.on().end()) {
        if (Finished(quest, on->second)) {
          figure.mark = '?';
        }
      } else if (figure.mark == 0 && !std::ranges::contains(yours.done(), id) &&
                 Meets(flags, quest.needs(), quest.unless())) {
        figure.mark = '!';
      }
    }
    for (const uint32_t id : figure.meets) {
      const auto on = yours.on().find(id);
      if (on == yours.on().end() || figure.mark == '?') {
        continue;
      }
      const quests::Quest& quest = content.quests.at(id);
      if (std::ranges::any_of(Waiting(quest, on->second), [&](int meet) {
            return quest.meet(meet).npc() == figure.kind;
          })) {
        figure.mark = kToMeet;
      }
    }
  }
}

bool DrawQuestTracker(const Content& content, const protocol::Quests& yours,
                      int land, Vector2 at, bool touch, bool single) {
  if (yours.on().empty()) {
    return false;
  }
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const Fonts& fonts = GetFonts();
  // Clear of the smoke around the minimap.
  const float top = at.y + Ui(touch ? 10.0f : 34.0f);
  float y = top;
  float widest = 0.0f;
  if (const ImGuiWindow* last = ImGui::FindWindowByName("##tracker");
      last != nullptr) {
    const ImVec2 size = last->Size;
    looks::Dusk({touch ? at.x : at.x - size.x, top},
                {touch ? at.x + size.x : at.x + Ui(14.0f), top + size.y}, 0.8f);
  }
  const auto line = [&](ImFont* font, float size, ImU32 color,
                        const std::string& text) {
    size = Ui(1.0f) + size;
    const ImVec2 extent = looks::RibbonSize(font, size, text);
    const float left = touch ? at.x : at.x + Ui(14.0f) - extent.x;
    looks::Write(draw, font, size, {left + Ui(8.0f), y + Ui(2.0f)},
                 looks::InkFor(color, looks::Ground::kInk), text);
    widest = std::max(widest, extent.x);
    y += extent.y + Ui(2.0f);
  };

  bool first = true;
  for (const TrackerLine& shown : TrackerLines(content, yours, land, single)) {
    switch (shown.kind) {
      case TrackerLine::Kind::kTitle:
        y += first ? 0.0f : Ui(6.0f);
        line(fonts.title, Ui(25.0f), colors::kGoldLight, shown.text);
        break;
      case TrackerLine::Kind::kLeft:
        line(fonts.text, Ui(16.0f), colors::kPaper, shown.text);
        break;
      case TrackerLine::Kind::kPerson:
        line(fonts.text, Ui(16.0f), colors::kPaper,
             absl::StrCat(ICON_FA_COMMENT " ", shown.text));
        break;
      case TrackerLine::Kind::kPlace:
        line(fonts.text, Ui(16.0f), colors::kPaper,
             absl::StrCat(ICON_FA_LOCATION_DOT " ", shown.text));
        break;
      case TrackerLine::Kind::kDone:
        line(fonts.text, Ui(16.0f), colors::kPaper,
             absl::StrCat(ICON_FA_CHECK " ", shown.text));
        break;
    }
    first = false;
  }
  y += Ui(6.0f);
  ImGui::SetNextWindowPos({touch ? at.x : at.x - widest, top});
  ImGui::SetNextWindowSize({widest, y - top});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
  ImGui::Begin("##tracker", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                   ImGuiWindowFlags_NoFocusOnAppearing |
                   ImGuiWindowFlags_NoBringToFrontOnFocus);
  const bool clicked = ImGui::InvisibleButton("##quests", {widest, y - top});
  if (ImGui::IsItemHovered()) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  }
  FadeWhenLeftAlone();
  ImGui::End();
  ImGui::PopStyleVar();
  return clicked;
}

}  // namespace nanommo
