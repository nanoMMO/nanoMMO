#include "client/app/windows.h"

#include <algorithm>
#include <array>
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
#include "client/ui/game_menu.h"
#include "client/ui/looks/look.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr std::array<std::pair<int, MenuTab>, 7> kTabKeys = {{
    {KEY_C, MenuTab::kCharacter},
    {KEY_P, MenuTab::kSkills},
    {KEY_T, MenuTab::kQuests},
    {KEY_M, MenuTab::kMap},
    {KEY_K, MenuTab::kCrafting},
    {KEY_Y, MenuTab::kSocial},
    {KEY_G, MenuTab::kSocial},
}};

}  // namespace

Windows::Windows(const Content& content)
    : character(content.items, content.factions, content.skills),
      bag(content.items),
      item_previews(content.items),
      trade(content.items),
      // A phone's screen has little room, and its chat starts closed.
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
  if (game_menu.open()) {
    game_menu.Close();
  } else if (menu.settings_open()) {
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

void Windows::OpenMenu() {
  if (looks::Modern()) {
    game_menu.Open();
  } else {
    menu.Toggle();
  }
}

void Windows::Gather() {
  const auto take = [this](bool* shown, MenuTab tab) {
    if (std::exchange(*shown, false)) {
      game_menu.Open(tab);
    }
  };
  take(character.mutable_visible(), MenuTab::kCharacter);
  take(skills.mutable_visible(), MenuTab::kSkills);
  take(quest_log.mutable_visible(), MenuTab::kQuests);
  take(&map_open, MenuTab::kMap);
  take(craft.mutable_visible(), MenuTab::kCrafting);
  take(guild.mutable_visible(), MenuTab::kSocial);
  const bool helped = std::exchange(*help.mutable_visible(), false);
  if (helped || menu.open() || menu.settings_open()) {
    menu.Close();
    menu.CloseSettings();
    menu.set_helps(helped);
    game_menu.Open(MenuTab::kSettings);
  }
}

void Windows::ToggleSettings(bool helps) {
  const bool there = game_menu.open() &&
                     game_menu.tab() == MenuTab::kSettings &&
                     menu.helps() == helps;
  menu.set_helps(helps);
  if (there) {
    game_menu.Close();
  } else {
    game_menu.Open(MenuTab::kSettings);
  }
}

void Windows::Keys() {
  if (looks::Modern()) {
    if (Writing()) {
      return;
    }
    game_menu.Keys();
    for (const auto& [key, tab] : kTabKeys) {
      if (IsKeyPressed(key)) {
        game_menu.Toggle(tab);
      }
    }
    if (IsKeyPressed(KEY_H)) {
      ToggleSettings(true);
    }
    if (IsKeyPressed(KEY_O)) {
      ToggleSettings(false);
    }
    if (IsKeyPressed(KEY_I)) {
      bag.Toggle();
    }
    return;
  }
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
    quest.Open(npc.id, npc.kind, npc.name, npc.quests);
  } else {
    trainer.Open(npc.id, npc.name, npc.teaches);
  }
}

void Windows::Render(const Renderer& renderer) {
  character.Render(renderer, looks::Modern() && game_menu.showing() &&
                                 game_menu.tab() == MenuTab::kCharacter);
  item_previews.Render(renderer);
}

Menu::Choice Windows::Build(Link& connection, const protocol::Input& sent,
                            const std::vector<Figure>& figures,
                            const Content& content, const Layout& layout,
                            uint32_t pick_up, Settings& settings,
                            bool* reset_hotbar, Hotbar& hotbar) {
  const protocol::World& world = connection.world();
  if (looks::Modern()) {
    Gather();
  }
  // What's in the world waits under the full-screen menu.
  const bool under = looks::Modern() && game_menu.open();
  // On a computer the events have a window of their own while it's open.
  const bool events_apart = settings.ui.events && !layout.touch;
  if (events_apart && !under) {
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
  if (std::optional<std::string> line =
          under ? std::nullopt
                : chat.Build(connection.chat(), content, layout.chat,
                             layout.chat_button)) {
    protocol::Input say = sent;
    const std::optional<items::Stack> linked = chat.TakeLink(*line);
    say.set_mark(chat.TakeMark(*line));
    // An unknown command brings up the ones the game knows.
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
  // Keeps the settings from being written for a size that rounds the same.
  if (chat.open() && !under) {
    const Vector2 kept = chat.kept_size();
    if (std::abs(kept.x - settings.ui.chat_width) >= 0.5f ||
        std::abs(kept.y - settings.ui.chat_height) >= 0.5f) {
      settings.ui.chat_width = std::round(kept.x);
      settings.ui.chat_height = std::round(kept.y);
    }
  }
  if (!under) {
    BuildMeetings(connection, sent, figures);
  }
  if (const std::optional<protocol::Input> given_up =
          quest_log.Build(connection.quests())) {
    protocol::Input ask = sent;
    ask.MergeFrom(*given_up);
    connection.Send(ask);
  }
  // With what we've just done in the bag in it already.
  const protocol::Inventory shown =
      predicted_bag.Shown(connection.inventory(), GetFrameTime());
  std::optional<protocol::ItemAction> item =
      character.Build(figures, world, shown);
  if (!connection.trade().partner().empty() && !trading) {
    *bag.mutable_visible() = true;
    game_menu.Close();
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
  party.Follow(connection.party(), figures, content.items);
  if (const std::optional<protocol::PartyAction> answer =
          party.Build(connection.party(), world.you(), layout.party,
                      !layout.touch && !under, !under)) {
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
  if (looks::Modern()) {
    const Menu::Choice choice = BuildMenu(connection, sent, figures, shown,
                                          settings, reset_hotbar, hotbar);
    if (layout.touch && !under) {
      bool opens = false;
      menu.BuildTouchButtons(bag.mutable_visible(), &opens, layout.buttons);
      if (opens) {
        game_menu.Open();
      }
    }
    GiveKeysToMenu(game_menu.open());
    return choice;
  }
  if (game_menu.showing()) {
    game_menu.Close();
    GiveKeysToMenu(false);
  }
  menu.BuildButtons(windows, layout.buttons);
  return menu.Build(settings, reset_hotbar, windows);
}

void Windows::BuildMeetings(Link& connection, const protocol::Input& sent,
                            const std::vector<Figure>& figures) {
  const protocol::World& world = connection.world();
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
}

Menu::Choice Windows::BuildMenu(Link& connection, const protocol::Input& sent,
                                const std::vector<Figure>& figures,
                                const protocol::Inventory& shown,
                                Settings& settings, bool* reset_hotbar,
                                Hotbar& hotbar) {
  const protocol::World& world = connection.world();
  const auto you = std::ranges::find_if(figures, &Figure::you);
  MenuHealth health;
  if (you != figures.end()) {
    health = {.health = static_cast<int>(you->health),
              .most = std::max(static_cast<int>(you->max_health), 1),
              .level = static_cast<int>(you->level),
              .experience = static_cast<float>(world.experience()) /
                            static_cast<float>(
                                std::max<uint64_t>(world.next_level(), 1))};
  }
  Menu::Choice choice = Menu::Choice::kNothing;
  game_menu.set_view(game_menu.tab() == MenuTab::kSettings &&
                     menu.wants_view());
  const std::optional<MenuPage> page = game_menu.Begin(health);
  if (!page) {
    return choice;
  }
  std::optional<protocol::Input> ask;
  const auto asks = [&]() -> protocol::Input& {
    return ask ? *ask : ask.emplace(sent);
  };
  switch (game_menu.tab()) {
    case MenuTab::kCharacter:
      if (const std::optional<protocol::ItemAction> item =
              character.BuildPage(*page, figures, world, shown)) {
        *asks().mutable_item() = *item;
        predicted_bag.Act(shown, *item);
      }
      break;
    case MenuTab::kQuests:
      if (const std::optional<protocol::Input> given_up =
              quest_log.BuildPage(*page, connection.quests())) {
        asks().MergeFrom(*given_up);
      }
      break;
    case MenuTab::kSkills:
      skills.BuildPage(*page, hotbar, world);
      break;
    case MenuTab::kMap:
      land_map.BuildPage(*page, figures);
      break;
    case MenuTab::kCrafting:
      if (const std::optional<protocol::CraftAction> crafted = craft.BuildPage(
              *page, shown, connection.quests(), world.crafting())) {
        *asks().mutable_craft() = *crafted;
      }
      break;
    case MenuTab::kSocial: {
      MenuPage left = *page;
      left.max.x = page->min.x + page->wide() * 0.36f;
      MenuPage right = *page;
      right.min.x = page->min.x + page->wide() * 0.46f;
      if (const std::optional<protocol::PartyAction> asked =
              party.BuildPage(left, connection.party())) {
        *asks().mutable_party() = *asked;
      }
      if (const std::optional<protocol::GuildAction> asked =
              guild.BuildPage(right, connection.guild(), world.you())) {
        *asks().mutable_guild() = *asked;
      }
      break;
    }
    case MenuTab::kSettings:
      choice = menu.BuildTab(*page, settings, reset_hotbar);
      if (choice != Menu::Choice::kNothing) {
        game_menu.Close();
      }
      break;
  }
  game_menu.End();
  if (ask) {
    connection.Send(*ask);
  }
  return choice;
}

}  // namespace nanommo
