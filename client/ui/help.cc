#include "client/ui/help.h"

#include <array>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/platform/key_table.h"
#include "client/ui/key_names.h"
#include "client/ui/menu.h"
#include "client/ui/theme.h"

namespace nanommo {

std::vector<std::string> HelpLines(HelpPage page) {
  std::vector<std::string> lines;
  const auto add = [&](const char* line) { lines.emplace_back(line); };
  const auto add_keyed = [&](const char* line,
                             std::initializer_list<Action> actions) {
    lines.push_back(Keyed(line, actions));
  };
  const bool touch = TouchScreen();
  switch (page) {
    case HelpPage::kMoving:
      if (touch) {
        add(Tr("The stick in the bottom left walks, and pushed far, it runs."));
        add(Tr(
            "Tap the ground, or a place on the map, and you walk there, round "
            "what's in the way."));
        add(
            Tr("The button over the big one jumps, higher while you hold it, "
               "over low things in your way or onto them."));
        add(
            Tr("The button left of the big one dashes a few meters the way you "
               "walk. It fills up until the next one."));
        add(
            Tr("In deep water you swim, and two buttons on the right dive and "
               "rise."));
        add(Tr(
            "A mount with wings takes off when you hold the jump button. The "
            "same two buttons then climb, and sink to land."));
        add(
            Tr("Drag across the world to turn the camera, and pinch to zoom in "
               "and out."));
        add(
            Tr("The magic over a gate leads to another land. Tap it to go "
               "through."));
        break;
      }
      add_keyed(N_("$0 $1 $2 $3 walk, and $4 runs."),
                {Action::kWalkAhead, Action::kWalkLeft, Action::kWalkBack,
                 Action::kWalkRight, Action::kRun});
      add_keyed(N_("Double-click the ground, or click a place on the map ($0), "
                   "and you walk there, round what's in the way."),
                {Action::kMap});
      add_keyed(N_("$0 jumps, higher while you hold it, over low things in "
                   "your way or onto them."),
                {Action::kJump});
      add_keyed(N_("$0, or a key that walks tapped twice, dashes a few meters "
                   "that way. The thin line under your health fills up until "
                   "the next one."),
                {Action::kDash});
      add_keyed(N_("In deep water you swim. $0 held down dives, and $1 rises."),
                {Action::kDash, Action::kJump});
      add_keyed(N_("A mount with wings takes off when you hold $0. $0 then "
                   "climbs, and $1 sinks to land."),
                {Action::kJump, Action::kDash});
      add_keyed(N_("Drag the open ground, or hold the right button, to turn "
                   "the camera. $0 and $1 turn it too, and the mouse wheel "
                   "zooms in and out."),
                {Action::kTurnLeft, Action::kTurnRight});
      add_keyed(N_("The magic over a gate leads to another land. Press $0 "
                   "beside it, or click it, to go through."),
                {Action::kUse});
      break;
    case HelpPage::kFighting:
      if (touch) {
        add(Tr(
            "Tap a monster to pick it. The name and health show over it, and "
            "in the frame at the top, which a tap lets go of."));
        add(
            Tr("The big button in the bottom right swings what you hold at the "
               "monster you picked, or at the nearest. Too far away, you run "
               "up to it first."));
        add(
            Tr("The buttons round it use your skills, a page at a time, which "
               "the last one turns. Trainers teach you more of them."));
        add(
            Tr("The potion beyond them heals you. It's the one in your bag "
               "that fits the health you've lost."));
        add(Tr(
            "A monster stands still and glows before a skill lands. Step out "
            "of reach in time, or jump over a sweep along the ground."));
        add(Tr("When you die, wait for the count, then tap Respawn."));
        break;
      }
      add_keyed(N_("Click a monster to pick it, or press $0 for the nearest "
                   "and again for the next. The name and health show over it, "
                   "and in the frame at the top."),
                {Action::kNextTarget});
      add_keyed(N_("Strike, on $0 until you move it, swings what you hold at "
                   "the monster you picked, or at the nearest. Too far away, "
                   "you run up to it first. A click on a monster in reach "
                   "swings too."),
                {Action::kSlot1});
      add(
          Tr("The keys on the hotbar use the skills there, and with Shift, "
             "those on the second row. Trainers teach you more of them."));
      add_keyed(N_("$0 drinks a healing potion from your bag, the one that "
                   "fits the health you've lost. It's beside the hotbar."),
                {Action::kDrink});
      add(
          Tr("A monster stands still and glows before a skill lands. Step out "
             "of reach in time, or jump over a sweep along the ground."));
      add(Tr("When you die, wait for the count, then click Respawn."));
      break;
    case HelpPage::kItems:
      add_keyed(N_("What a monster drops goes into your bag ($0)."),
                {Action::kBag});
      if (touch) {
        add(
            Tr("Tap an item twice to use it, wear it, or take it off. Hold it "
               "for a menu, where Split moves half a stack."));
      } else {
        add_keyed(N_("Double-click an item to use it, wear it, or take it off. "
                     "Or drag it onto your character ($0)."),
                  {Action::kCharacter});
      }
      add(Tr("Drag an item out of the bag to throw it away."));
      add_keyed(N_("Crafting ($0) makes something from what's in your bag, "
                   "over a few seconds. Moving, or being hit, stops it, and "
                   "nothing's lost."),
                {Action::kCrafting});
      if (touch) {
        add(
            Tr("Tap a crystal to mine it, with a pickaxe in your bag, or a "
               "foxglove, a fire lily or a glowcap to pick it."));
      } else {
        add_keyed(N_("Press $0 beside a crystal to mine it, with a pickaxe in "
                     "your bag, or beside a foxglove, a fire lily or a glowcap "
                     "to pick it."),
                  {Action::kUse});
      }
      add(Tr("To trade with someone, type /trade and their name in the chat."));
      break;
    case HelpPage::kQuests:
      add(
          Tr("Someone with a ! over them has a quest for you. Click them to "
             "take it."));
      add(
          Tr("A ? over them means you've done it: click them again to turn it "
             "in, for your prize."));
      add(
          Tr("A speech bubble over someone means one of your quests asks you "
             "to meet them. Click them and hear them out."));
      add(Tr("The quests you're on show in the top right, under the minimap."));
      add_keyed(N_("$0 opens your quests: how far you've got with each, what "
                   "it gives, and a way to give one up, which the giver then "
                   "gives again."),
                {Action::kQuests});
      break;
    case HelpPage::kGuilds:
      add_keyed(N_("$0 opens your guild: found one, ask people in, and see "
                   "who's online."),
                {Action::kGuild});
      add(Tr(
          "To ask someone to a duel, type /duel and their name in the chat."));
      add(Tr(
          "A guild's leader can type /war and another guild's name, to ask "
          "it to war for 30 minutes. The other guild's players have red names, "
          "and you can fight them anywhere."));
      break;
    case HelpPage::kChat:
      add(Tr("Enter opens the chat, and Enter again sends what you typed."));
      add(Tr("/g and a space first talks to your guild."));
      add(
          Tr("/trade, /duel or /war and a name asks for a trade, a duel or a "
             "war."));
      break;
  }
  return lines;
}

}  // namespace nanommo
