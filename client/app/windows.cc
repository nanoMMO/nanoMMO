#include "client/app/windows.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/platform/device.h"
#include "client/platform/input.h"
#include "client/ui/events_window.h"
#include "client/ui/theme.h"

namespace nanommo {

Windows::Windows(const Content& content)
    : character(content.items, content.factions),
      bag(content.items),
      item_previews(content.items),
      trade(content.items),
      // A phone's screen has little room, so its chat starts closed.
      chat(!TouchScreen()),
      trainer(content.skills),
      merchant(content.items),
      design(content.skills),
      herald(content.factions, content.campus),
      quest(content),
      quest_log(content),
      craft(content),
      predicted_bag(content.items) {}

bool Windows::CloseTop() {
  if (menu.settings_open()) {
    menu.CloseSettings();
  } else if (menu.open()) {
    menu.Close();
  } else if (map_open) {
    map_open = false;
  } else if (*help.mutable_visible()) {
    help.Toggle();
  } else if (quest_log.visible()) {
    quest_log.Toggle();
  } else if (design.open()) {
    design.Close();
  } else if (talk.open() || trainer.open() || merchant.open() || quest.open() ||
             herald.open()) {
    talk.Close();
    trainer.Close();
    merchant.Close();
    quest.Close();
    herald.Close();
  } else if (bag.visible()) {
    bag.Toggle();
  } else if (craft.visible()) {
    craft.Toggle();
  } else if (skills.visible()) {
    skills.Toggle();
  } else if (guild.visible()) {
    guild.Toggle();
  } else if (*character.mutable_visible()) {
    character.Toggle();
  } else {
    return false;
  }
  return true;
}

void Windows::Keys() {
  if (Typing()) {
    return;
  }
  if (IsKeyPressed(KEY_M)) {
    map_open = !map_open;
  }
  if (IsKeyPressed(KEY_C)) {
    character.Toggle();
  }
  if (IsKeyPressed(KEY_I)) {
    bag.Toggle();
  }
  if (IsKeyPressed(KEY_G)) {
    guild.Toggle();
  }
  if (IsKeyPressed(KEY_K)) {
    craft.Toggle();
  }
  if (IsKeyPressed(KEY_P)) {
    skills.Toggle();
  }
  if (IsKeyPressed(KEY_H)) {
    help.Toggle();
  }
  if (IsKeyPressed(KEY_Y)) {
    party.Toggle();
  }
  if (IsKeyPressed(KEY_T)) {
    quest_log.Toggle();
  }
  if (IsKeyPressed(KEY_O)) {
    if (menu.settings_open()) {
      menu.CloseSettings();
    } else {
      menu.OpenSettings();
    }
  }
}

void Windows::Open(const Figure& npc) {
  if (npc.talks) {
    talk.Open(npc.id, npc.name);
  } else if (npc.faction != 0) {
    herald.Open(npc.id, npc.name, npc.faction);
  } else if (!npc.sells.empty()) {
    merchant.Open(npc.id, npc.name, npc.sells);
  } else if (!npc.quests.empty() || npc.teaches.empty()) {
    // One that teaches nothing has its lines to say, as a gate guard does.
    quest.Open(npc.id, npc.kind, npc.name, npc.quests);
  } else {
    trainer.Open(npc.id, npc.name, npc.teaches);
  }
}

void Windows::Render(const Renderer& renderer) {
  character.Render(renderer);
  item_previews.Render(renderer);
}

Menu::Choice Windows::Build(Link& connection, const protocol::Input& sent,
                            const std::vector<Figure>& figures,
                            const Content& content, const Layout& layout,
                            uint32_t pick_up, Settings& settings,
                            bool* reset_hotbar) {
  const protocol::World& world = connection.world();
  // On a computer the game's events have a window of their own while it's
  // open, and the chat shows them otherwise.
  const bool events_apart = settings.ui.events && !layout.touch;
  if (events_apart) {
    BuildEvents(connection.chat(), content, layout.events, &settings.ui.events);
  }
  chat.set_events(!events_apart);
  chat.set_times(settings.ui.chat_times);
  if (!chat_restored) {
    chat.Restore({settings.ui.chat_width, settings.ui.chat_height});
    chat_restored = true;
  }
  chat.set_game_master(world.has_game_master());
  {
    // Tab finishes the names of the players nearby and of the guild.
    std::vector<std::string> names;
    for (const Figure& figure : figures) {
      if (figure.you) {
        chat.set_you(figure.name);
      } else if (!figure.monster && !figure.npc && !figure.name.empty()) {
        names.push_back(figure.name);
      }
    }
    for (const protocol::GuildMember& member : connection.guild().members()) {
      if (member.id() != world.you() &&
          std::ranges::find(names, member.name()) == names.end()) {
        names.push_back(member.name());
      }
    }
    chat.set_names(std::move(names));
    std::vector<std::string> emotes;
    emotes.reserve(content.emotes.size());
    for (const auto& [id, emote] : content.emotes) {
      emotes.push_back(emote.name());
    }
    chat.set_emotes(std::move(emotes));
  }
  if (std::optional<std::string> line = chat.Build(
          connection.chat(), content, layout.chat, layout.chat_button)) {
    protocol::Input say = sent;
    const std::optional<items::Stack> linked = chat.TakeLink(*line);
    say.set_mark(chat.TakeMark(*line));
    // A command the game doesn't know brings up the ones it does, and stays
    // out of the chat.
    if (const std::optional<uint32_t> emote =
            EmoteLine(*line, content.emotes)) {
      say.set_emote(*emote);
    } else if (!ChatLine(*line, world.has_game_master(), say)) {
      chat.ShowHelp();
    }
    if (linked) {
      *say.mutable_link() = *linked;
    }
    connection.Send(say);
  }
  // Kept to the half point, which keeps the settings from being written for
  // a size that rounds the same.
  if (chat.open()) {
    const Vector2 kept = chat.kept_size();
    if (std::abs(kept.x - settings.ui.chat_width) >= 0.5f ||
        std::abs(kept.y - settings.ui.chat_height) >= 0.5f) {
      settings.ui.chat_width = std::round(kept.x);
      settings.ui.chat_height = std::round(kept.y);
    }
  }
  if (const std::optional<protocol::Talk> asked = talk.Build(figures)) {
    protocol::Input ask = sent;
    *ask.mutable_talk() = *asked;
    connection.Send(ask);
  }
  if (const std::optional<protocol::Learn> learn =
          trainer.Build(figures, world)) {
    protocol::Input ask = sent;
    *ask.mutable_learn() = *learn;
    connection.Send(ask);
  }
  if (const std::optional<protocol::Buy> bought =
          merchant.Build(figures, connection.inventory())) {
    protocol::Input ask = sent;
    *ask.mutable_buy() = *bought;
    connection.Send(ask);
  }
  if (chat.TakeDesign()) {
    design.Open();
  }
  if (const std::optional<protocol::Design> designed = design.Build(figures)) {
    protocol::Input ask = sent;
    *ask.mutable_design() = *designed;
    connection.Send(ask);
  }
  if (const std::optional<protocol::Input> heard = herald.Build(
          figures, world.battle(), static_cast<int64_t>(std::time(nullptr)))) {
    protocol::Input ask = sent;
    ask.MergeFrom(*heard);
    connection.Send(ask);
  }
  if (const std::optional<protocol::Input> taken =
          quest.Build(figures, connection.quests())) {
    protocol::Input ask = sent;
    ask.MergeFrom(*taken);
    connection.Send(ask);
  }
  if (const std::optional<protocol::Input> given_up =
          quest_log.Build(connection.quests())) {
    protocol::Input ask = sent;
    ask.MergeFrom(*given_up);
    connection.Send(ask);
  }
  // What the player does with their items, in either window, goes with what
  // we sent last, like a line of chat, into the bag as it'll be, with what
  // we've just done in it already.
  const protocol::Inventory shown =
      predicted_bag.Shown(connection.inventory(), GetFrameTime());
  std::optional<protocol::ItemAction> item =
      character.Build(figures, world, shown);
  // A trade that opens opens the bag too, to drag what's offered from.
  if (!connection.trade().partner().empty() && !trading) {
    *bag.mutable_visible() = true;
  }
  trading = !connection.trade().partner().empty();
  if (std::optional<protocol::ItemAction> in_bag =
          bag.Build(shown, connection.trade().yours())) {
    item = std::move(in_bag);
  }
  if (std::optional<items::Stack> linked = bag.TakeLink()) {
    chat.Link(*std::move(linked), content.items);
  }
  if (pick_up != 0 && !item) {
    item.emplace().set_pick_up(pick_up);
  }
  if (item) {
    protocol::Input ask = sent;
    *ask.mutable_item() = *item;
    connection.Send(ask);
    predicted_bag.Act(shown, *item);
  }
  if (const std::optional<protocol::CraftAction> crafted =
          craft.Build(shown, connection.quests(), world.crafting())) {
    protocol::Input ask = sent;
    *ask.mutable_craft() = *crafted;
    connection.Send(ask);
  }
  if (std::optional<protocol::GuildInvite> invite = connection.TakeInvite()) {
    guild.Invited(*std::move(invite));
  }
  if (const std::optional<protocol::GuildAction> asked =
          guild.Build(connection.guild(), world.you())) {
    protocol::Input ask = sent;
    *ask.mutable_guild() = *asked;
    connection.Send(ask);
  }
  if (const std::optional<protocol::TradeAction> asked =
          trade.Build(connection.trade())) {
    protocol::Input ask = sent;
    *ask.mutable_trade() = *asked;
    connection.Send(ask);
  }
  if (const std::optional<protocol::DuelAction> answer =
          duel.Build(connection.duel())) {
    protocol::Input ask = sent;
    *ask.mutable_duel() = *answer;
    connection.Send(ask);
  }
  // Under your frame, on a computer. A touch screen has the chat's button
  // there, and shows the question alone.
  if (const std::optional<protocol::PartyAction> answer = party.Build(
          connection.party(), world.you(),
          {layout.player_frame.min.x, layout.player_frame.max.y + Ui(10.0f)},
          !layout.touch)) {
    protocol::Input ask = sent;
    *ask.mutable_party() = *answer;
    connection.Send(ask);
  }
  help.Build();
  const OpenWindows windows{.character = character.mutable_visible(),
                            .bag = bag.mutable_visible(),
                            .quests = quest_log.mutable_visible(),
                            .guild = guild.mutable_visible(),
                            .crafting = craft.mutable_visible(),
                            .skills = skills.mutable_visible(),
                            .map = &map_open,
                            .help = help.mutable_visible()};
  menu.BuildButtons(windows, layout.buttons);
  return menu.Build(settings, reset_hotbar, windows);
}

}  // namespace nanommo
