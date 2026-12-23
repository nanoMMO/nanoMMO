#include "client/ui/quest_window.h"

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/figures/item_previews.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/icon.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/pages.h"
#include "client/ui/theme.h"
#include "common/content/quests.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

constexpr float kLeave = 6.0f;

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
  ImFont* font = GetFonts().text;
  const float size = Ui(20.0f);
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

void DrawGoal(const Content& content, const quests::Quest& quest,
              std::optional<uint32_t> saved) {
  const uint32_t wanted = std::max(GoalOf(quest), 1u);
  const uint32_t reached =
      saved ? std::min(ReachedOf(quest, *saved), wanted) : 0;
  const float tally =
      saved ? looks::DrawTally(ImGui::GetWindowDrawList(),
                               ImGui::GetCursorScreenPos(), reached, wanted)
            : 0.0f;
  if (tally > 0.0f) {
    ImGui::Dummy({tally, Ui(28.0f)});
    ImGui::SameLine();
  }
  const std::string ask = GoalText(content, quest);
  ImGui::TextUnformatted(
      saved ? absl::StrCat(ask, "  ", reached, " / ", wanted).c_str()
            : ask.c_str());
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
}

std::optional<protocol::Input> QuestWindow::Build(
    const std::vector<Figure>& figures, const protocol::Quests& yours) {
  if (!npc_) {
    return std::nullopt;
  }
  if (WalkedAway(figures, *npc_, kLeave)) {
    npc_.reset();
    return std::nullopt;
  }
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x / 2, display.y * 0.46f},
                          ImGuiCond_Appearing, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({Ui(400.0f), 0.0f});
  bool open = true;
  BeginPanel(name_.c_str(), &open,
             ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
  std::optional<protocol::Input> ask;
  const std::set<std::string> flags(yours.flags().begin(), yours.flags().end());
  const npcs::Kind& kind = content_.npcs.kinds.at(kind_);
  for (const npcs::Line& line : kind.lines()) {
    if (Meets(flags, line.needs(), line.unless())) {
      ImGui::TextWrapped("%s", TextOf(kind, line));
      ImGui::Spacing();
    }
  }
  bool button = false;
  for (const uint32_t id : quests_) {
    const quests::Quest& quest = content_.quests.at(id);
    const auto on = yours.on().find(id);
    const bool done = std::ranges::find(yours.done(), id) != yours.done().end();
    if (on == yours.on().end() && !done &&
        !Meets(flags, quest.needs(), quest.unless())) {
      continue;
    }
    if (id != quests_.front()) {
      ImGui::Spacing();
    }
    ImGui::PushID(static_cast<int>(id));
    DrawQuest(
        content_, quest,
        on == yours.on().end() ? std::nullopt : std::optional(on->second));
    ImGui::Spacing();
    if (done) {
      ImGui::TextDisabled("%s", Tr("Done"));
    } else if (on == yours.on().end()) {
      if (GameButton("Take the quest", 0.0f, true)) {
        ask.emplace();
        ask->mutable_take()->set_npc(*npc_);
        ask->mutable_take()->set_quest(id);
      }
    } else if (!Finished(quest, on->second)) {
      ImGui::TextDisabled(
          "%s", absl::Substitute(quest.meet().empty() ? Tr("$0 of $1 killed")
                                                      : Tr("$0 of $1 met"),
                                 ReachedOf(quest, on->second), GoalOf(quest))
                    .c_str());
    } else if (GameButton("Turn it in", 0.0f, true)) {
      ask.emplace();
      ask->mutable_turn_in()->set_npc(*npc_);
      ask->mutable_turn_in()->set_quest(id);
    }
    button = !done && (on == yours.on().end() || Finished(quest, on->second));
    ImGui::PopID();
  }
  if (trades_) {
    if (button) {
      ImGui::SameLine();
    }
    if (GameButton("What else?")) {
      more_ = npc_;
      open = false;
    }
  }
  EndPanel();
  if (!open) {
    npc_.reset();
  }
  return ask;
}

std::string GoalText(const Content& content, const quests::Quest& quest) {
  if (quest.meet().empty()) {
    return absl::Substitute(Tr("Kill $0"), Monsters(content, quest.kill()));
  }
  return absl::Substitute(
      TrN("Meet $0 person", "Meet $0 people", quest.meet_size()),
      quest.meet_size());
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
  for (const auto& [quest, saved] : on) {
    lines.push_back({Kind::kTitle, NameOf(*quest)});
    if (quest->meet().empty()) {
      const std::string wanted = Monsters(content, quest->kill());
      if (Finished(*quest, saved)) {
        // Translators: How many they've killed, of so many of a kind of
        // monster, such as 3 Skeletons.
        lines.push_back({Kind::kDone,
                         absl::Substitute(Tr("$0 / $1, done"), saved, wanted)});
      } else {
        lines.push_back({Kind::kLeft, absl::StrCat(saved, " / ", wanted)});
      }
    } else if (!TakesPlaceIn(*quest, Lands()[land].name)) {
      lines.push_back(
          {Kind::kLeft, absl::Substitute(Tr("In the $0"),
                                         Tr("land", quest->land().c_str()))});
    } else if (Finished(*quest, saved)) {
      const auto giver = content.npcs.kinds.find(quest->giver());
      lines.push_back(
          {Kind::kDone, absl::Substitute(Tr("Go back to the $0"),
                                         giver != content.npcs.kinds.end()
                                             ? NameOf(giver->second)
                                             : Tr("someone"))});
    } else {
      for (const int meet : Waiting(*quest, saved)) {
        lines.push_back(
            {Kind::kPerson, PersonOf(content, *quest, quest->meet(meet))});
      }
    }
  }
  return lines;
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
                      int land, Vector2 at, bool touch) {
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
  for (const TrackerLine& shown : TrackerLines(content, yours, land, touch)) {
    switch (shown.kind) {
      case TrackerLine::Kind::kTitle:
        y += first ? 0.0f : Ui(6.0f);
        line(fonts.bold, Ui(17.0f), colors::kGoldLight, shown.text);
        break;
      case TrackerLine::Kind::kLeft:
        line(fonts.text, Ui(16.0f), colors::kPaper, shown.text);
        break;
      case TrackerLine::Kind::kPerson:
        line(fonts.text, Ui(16.0f), colors::kPaper,
             absl::StrCat(ICON_FA_COMMENT " ", shown.text));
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
