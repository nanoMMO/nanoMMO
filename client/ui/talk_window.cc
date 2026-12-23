#include "client/ui/talk_window.h"

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/text_field.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/pages.h"
#include "client/ui/theme.h"
#include "common/content/quests.h"

namespace nanommo {

namespace {

constexpr float kLeave = 6.0f;

}  // namespace

void TalkWindow::Open(uint32_t npc, std::string name) {
  npc_ = npc;
  name_ = std::move(name);
  told_.reset();
  focus_ = true;
}

bool TalkWindow::Hear(const Figure& npc, const protocol::Quests& yours) {
  for (const uint32_t id : npc.meets) {
    const auto on = yours.on().find(id);
    const auto quest = content_.quests.find(id);
    if (on == yours.on().end() || quest == content_.quests.end()) {
      continue;
    }
    for (const int meet : Waiting(quest->second, on->second)) {
      if (quest->second.meet(meet).npc() == npc.kind) {
        npc_ = npc.id;
        name_ = npc.name;
        told_ = Told{.quest = id, .meet = meet};
        return true;
      }
    }
  }
  return false;
}

std::optional<protocol::Input> TalkWindow::Build(
    const std::vector<Figure>& figures) {
  if (!npc_) {
    return std::nullopt;
  }
  const uint32_t npc = *npc_;
  if (WalkedAway(figures, npc, kLeave)) {
    npc_.reset();
    return std::nullopt;
  }
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  if (!told_) {
    ImGui::SetNextWindowPos({display.x / 2, display.y * 0.46f},
                            ImGuiCond_Appearing, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({Ui(380.0f), 0.0f});
  } else if (display.y < Ui(700.0f) && display.x > display.y) {
    // Beside the NPC, who is near the middle of the screen.
    ImGui::SetNextWindowPos({display.x / 2 + Ui(36.0f), display.y * 0.76f},
                            ImGuiCond_Appearing, {0.0f, 1.0f});
    ImGui::SetNextWindowSize({Ui(400.0f), 0.0f});
  } else {
    // Below the NPC.
    ImGui::SetNextWindowPos({display.x / 2, display.y * 0.85f},
                            ImGuiCond_Appearing, {0.5f, 1.0f});
    ImGui::SetNextWindowSize({std::min(Ui(460.0f), display.x), 0.0f});
  }
  bool open = true;
  BeginPanel(name_.c_str(), &open,
             ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
  std::optional<protocol::Input> ask =
      told_ ? BuildTold(npc, *told_, &open) : BuildStory(npc, &open);
  EndPanel();
  if (!open) {
    npc_.reset();
  }
  return ask;
}

std::optional<protocol::Input> TalkWindow::BuildTold(uint32_t npc, Told& told,
                                                     bool* open) {
  const quests::Quest& quest = content_.quests.at(told.quest);
  const quests::Meet& meet = quest.meet(told.meet);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const float width = ImGui::GetContentRegionAvail().x;
  // The tallest page sets the height, which keeps the buttons in place.
  float tallest = 0.0f;
  for (int page = 0; page < meet.text_size(); ++page) {
    tallest =
        std::max(tallest, looks::StoryHeight(width, PageOf(quest, meet, page)));
  }
  looks::DrawStory(draw, ImGui::GetCursorScreenPos(), width,
                   PageOf(quest, meet, told.page));
  ImGui::Dummy({width, tallest});
  ImGui::Spacing();

  const bool last = told.page + 1 == meet.text_size();
  const float right = ImGui::GetCursorScreenPos().x + width;
  if (!last) {
    if (GameButton("Go on", 0.0f, true)) {
      ++told.page;
    }
  } else {
    if (GameButton("Thank you", 0.0f, true)) {
      *open = false;
    }
    ImGui::SameLine();
    if (GameButton("What else?")) {
      more_ = npc;
      *open = false;
    }
  }
  if (meet.text_size() > 1) {
    const std::string count =
        absl::StrCat(told.page + 1, " / ", meet.text_size());
    ImFont* font = GetFonts().text;
    const ImVec2 extent = looks::Extent(font, Ui(17.0f), count);
    const float top = ImGui::GetItemRectMin().y;
    looks::Say(draw, font, Ui(17.0f),
               {right - extent.x, top + (Ui(kButtonHeight) - extent.y) / 2.0f},
               looks::kDust, count);
  }
  if (!last || told.reported) {
    return std::nullopt;
  }
  told.reported = true;
  std::optional<protocol::Input> met(std::in_place);
  met->mutable_hear()->set_npc(npc);
  met->mutable_hear()->set_quest(told.quest);
  return met;
}

std::optional<protocol::Input> TalkWindow::BuildStory(uint32_t npc,
                                                      bool* open) {
  ImGui::TextWrapped("%s",
                     Tr("Give me a few words, and I'll tell you a story."));
  if (focus_) {
    ImGui::SetKeyboardFocusHere();
    focus_ = false;
  }
  ImGui::SetNextItemWidth(-FLT_MIN);
  const bool entered = TextField("##words", Tr("dragon, castle, gold"), words_,
                                 ImGuiInputTextFlags_EnterReturnsTrue);
  const bool asked = GameButton("Tell me a story", -1.0f, true);
  std::optional<protocol::Input> talk;
  if ((entered || asked) && words_[0] != '\0') {
    talk.emplace();
    talk->mutable_talk()->set_npc(npc);
    talk->mutable_talk()->set_words(words_.data());
    words_.fill('\0');
    *open = false;
  }
  return talk;
}

}  // namespace nanommo
