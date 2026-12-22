#include "client/ui/help_window.h"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/ui/menu.h"
#include "client/ui/theme.h"

namespace nanommo {

std::vector<std::string> HelpLines(HelpPage page) {
  std::vector<std::string> lines;
  const auto add = [&](const char* text) { lines.emplace_back(Tr(text)); };
  const bool touch = TouchScreen();
  switch (page) {
    case HelpPage::kMoving:
      if (touch) {
        add("The stick in the bottom left walks, and pushed far, it runs.");
        add("Tap the ground, or a place on the map, and you walk there, round "
            "what's in the way.");
        add("Drag across the world to turn the camera, and pinch to zoom in "
            "and out.");
        add("A gate takes you to another land.");
        break;
      }
      add("W A S D, or the arrows, walk, and Shift runs.");
      add("Double-click the ground, or click a place on the map (M), and you "
          "walk there, round what's in the way.");
      add("Q and E, or the right button held down, turn the camera, and the "
          "mouse wheel zooms in and out.");
      add("A gate takes you to another land.");
      break;
    case HelpPage::kFighting:
      if (touch) {
        add("Tap a monster to pick it. Its name and health show over it, and "
            "in the frame at the top, which a tap lets go of.");
        add("The big button in the bottom right swings what you hold at the "
            "monster you picked. Too far away, you run up to it first.");
        add("The buttons round it use your skills, a page at a time, which "
            "the last one turns. Trainers teach you more of them.");
        add("A monster stands still and glows before its skill lands. Step out "
            "of its reach in time.");
        add("When you die, wait for the count, then tap Respawn.");
        break;
      }
      add("Click a monster to pick it. Its name and health show over it, and "
          "in the frame at the top.");
      add("Space swings what you hold at the monster you picked. Too far "
          "away, you run up to it first.");
      add("1 to 9 use the skills on the hotbar, and with Shift, those on its "
          "second row. Trainers teach you more of them.");
      add("A monster stands still and glows before its skill lands. Step out "
          "of its reach in time.");
      add("When you die, wait for the count, then click Respawn.");
      break;
    case HelpPage::kItems:
      add("What a monster drops goes into your bag (I).");
      if (touch) {
        add("Tap an item twice to use it, wear it, or take it off. Hold it "
            "for its menu, where Split moves half a stack.");
      } else {
        add("Double-click an item to use it, wear it, or take it off. Or drag "
            "it onto your character (C).");
      }
      add("Drag an item out of the bag to throw it away.");
      add("Crafting (K) makes something from what's in your bag, over a few "
          "seconds. Moving, or being hit, stops it, and nothing's lost.");
      add("To trade with someone, type /trade and their name in the chat.");
      break;
    case HelpPage::kQuests:
      add("Someone with a ! over them has a quest for you. Click them to "
          "take it.");
      add("A ? over them means you've done it: click them again to turn it "
          "in, for your prize.");
      add("The quests you're on show in the top right, under the minimap.");
      add("T opens your quests: how far you've got with each, what it gives, "
          "and a way to give one up, which its giver then gives again.");
      break;
    case HelpPage::kGuilds:
      add("G opens your guild: found one, ask people in, and see who's "
          "online.");
      add("To ask someone to a duel, type /duel and their name in the chat.");
      add("A guild's leader can type /war and another guild's name, to ask "
          "it to war for 30 minutes. Its players' names are red, and you can "
          "fight them anywhere.");
      break;
    case HelpPage::kChat:
      add("Enter opens the chat, and Enter again sends what you typed.");
      add("/g and a space first talks to your guild.");
      add("/trade, /duel or /war and a name asks for a trade, a duel or a "
          "war.");
      break;
  }
  return lines;
}

void HelpWindow::Build() {
  if (!visible_) {
    return;
  }
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x / 2.0f, display.y * 0.45f},
                          ImGuiCond_FirstUseEver, {0.5f, 0.5f});
  ImGui::SetNextWindowSize(Ui(ImVec2{720.0f, 460.0f}), ImGuiCond_Appearing);
  ImGui::SetNextWindowSizeConstraints(Ui(ImVec2{560.0f, 320.0f}),
                                      Ui(ImVec2{1100.0f, 900.0f}));
  if (!BeginPanel(
          "Help", &visible_,
          ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse)) {
    EndPanel();
    return;
  }
  static constexpr std::array<const char*, 6> kIcons = {
      ICON_FA_PERSON_WALKING, ICON_FA_HAND_FIST,     ICON_FA_BAG_SHOPPING,
      ICON_FA_SCROLL,         ICON_FA_SHIELD_HALVED, ICON_FA_COMMENTS};
  ImGui::BeginChild("Pages", {Ui(190.0f), 0.0f});
  for (std::size_t i = 0; i < kHelpPages.size(); ++i) {
    const auto page = static_cast<HelpPage>(i);
    const std::string id = absl::StrCat("###", kHelpPages[i]);
    if (SideTab(id.c_str(), kIcons[i], Tr(kHelpPages[i]),
                !keys_ && page_ == page)) {
      page_ = page;
      keys_ = false;
    }
  }
  if (SideTab("###Keys", ICON_FA_KEYBOARD, Tr("Keys"), keys_)) {
    keys_ = true;
  }
  ImGui::EndChild();
  DrawUpright(ImGui::GetWindowDrawList(),
              {ImGui::GetItemRectMax().x + Ui(8.0f), ImGui::GetItemRectMin().y},
              ImGui::GetItemRectSize().y);
  ImGui::SameLine(0.0f, Ui(16.0f));
  ImGui::BeginChild("Page");
  if (keys_) {
    ImGui::SeparatorText(Tr("Keys"));
    BuildKeys();
  } else {
    ImGui::SeparatorText(Tr(kHelpPages[static_cast<std::size_t>(page_)]));
    for (const std::string& line : HelpLines(page_)) {
      ImGui::Bullet();
      ImGui::TextWrapped("%s", line.c_str());
    }
  }
  ImGui::EndChild();
  EndPanel();
}

}  // namespace nanommo
