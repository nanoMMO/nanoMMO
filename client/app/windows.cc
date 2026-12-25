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
#include "client/ui/looks/grounds.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

const Figure* NpcIn(const std::vector<Figure>& figures,
                    std::optional<uint32_t> id) {
  const auto npc = std::ranges::find_if(
      figures, [id](const Figure& f) { return f.npc && f.id == id; });
  return npc != figures.end() ? &*npc : nullptr;
}

}  // namespace

Windows::Windows(const Content& content)
    : character(content.items, content.factions, content.skills),
      bag(content.items),
      item_previews(content.items),
      trade(content.items),
      // Closed by default on a phone, where it covers most of the screen.
      chat(!TouchScreen()),
      talk(content),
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
  } else {
    return false;
  }
  return true;
}

void Windows::Keys() {
  if (Writing()) {
    return;
  }
  game_menu.Keys();
  if (IsKeyPressed(KEY_I)) {
    bag.Toggle();
  }
}

void Windows::Open(const Figure& npc, const protocol::Quests& quests) {
  if (!talk.Hear(npc, quests)) {
    OpenUsual(npc);
  }
}

void Windows::OpenUsual(const Figure& npc) {
  if (npc.mark == '?' || npc.mark == '!') {
    quest.Open(npc.id, npc.kind, npc.name, npc.quests,
               npc.talks || npc.faction != 0 || !npc.sells.empty() ||
                   !npc.teaches.empty());
  } else {
    OpenTrade(npc);
  }
}

void Windows::OpenTrade(const Figure& npc) {
  if (npc.talks) {
    talk.Open(npc.id, npc.name);
  } else if (npc.faction != 0) {
    herald.Open(npc.id, npc.name, npc.faction);
  } else if (!npc.sells.empty()) {
    merchant.Open(npc.id, npc.name, npc.sells);
  } else if (!npc.quests.empty() || npc.teaches.empty()) {
    quest.Open(npc.id, npc.kind, npc.name, npc.quests, false);
  } else {
    trainer.Open(npc.id, npc.name, npc.teaches);
  }
}

uint32_t Windows::TalksTo() const {
  for (const uint32_t npc :
       {talk.npc(), trainer.npc(), merchant.npc(), quest.npc(), herald.npc()}) {
    if (npc != 0) {
      return npc;
    }
  }
  return 0;
}

void Windows::Render(const Renderer& renderer, const Content& content) {
  if (game_menu.showing() && game_menu.tab() == MenuTab::kCharacter) {
    character.Render(renderer);
  }
  if (!game_menu.open()) {
    design.Render(renderer, content);
  }
  item_previews.Render(renderer);
}

Menu::Choice Windows::Build(Link& connection, const protocol::Input& sent,
                            const std::vector<Figure>& figures,
                            const Content& content, const Layout& layout,
                            const std::optional<protocol::ItemAction>& pick_up,
                            Settings& settings, bool* reset_hotbar,
                            Hotbar& hotbar, const Input& input) {
  const protocol::World& world = connection.world();
  const bool under = game_menu.open();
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
  // Tolerance keeps rounding from dirtying the settings each frame.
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
  // Includes actions the server hasn't acked yet.
  const protocol::Inventory shown =
      predicted_bag.Shown(connection.inventory(), GetFrameTime());
  if (!connection.trade().partner().empty() && !trading) {
    *bag.mutable_visible() = true;
    game_menu.Close();
  }
  trading = !connection.trade().partner().empty();
  std::optional<protocol::ItemAction> item =
      bag.Build(shown, connection.trade().yours());
  if (std::optional<items::Stack> linked = bag.TakeLink()) {
    chat.Link(*std::move(linked), content.items);
  }
  if (pick_up && !item) {
    item = pick_up;
  }
  if (item) {
    protocol::Input ask = sent;
    *ask.mutable_item() = *item;
    connection.Send(ask);
    predicted_bag.Act(shown, *item);
  }
  if (!under) {
    craft.DrawProgress(world.crafting());
  }
  if (std::optional<protocol::GuildInvite> invite = connection.TakeInvite()) {
    guild.Invited(*std::move(invite));
  }
  if (const std::optional<protocol::GuildAction> asked =
          guild.BuildQuestion()) {
    protocol::Input ask = sent;
    *ask.mutable_guild() = *asked;
    connection.Send(ask);
  }
  if (const std::optional<protocol::GuildAction> war =
          guild.BuildWarQuestion(connection.chat(), connection.guild())) {
    protocol::Input ask = sent;
    *ask.mutable_guild() = *war;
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
                      !layout.touch && !under, !under && !chat.open())) {
    protocol::Input ask = sent;
    *ask.mutable_party() = *answer;
    connection.Send(ask);
  }
  const Menu::Choice choice = BuildMenu(connection, sent, figures, shown,
                                        settings, reset_hotbar, hotbar, input);
  if (layout.touch && !under) {
    bool opens = false;
    menu.BuildTouchButtons(bag.mutable_visible(), &opens, layout.buttons);
    if (opens) {
      game_menu.Open();
    }
  }
  return choice;
}

void Windows::BuildMeetings(Link& connection, const protocol::Input& sent,
                            const std::vector<Figure>& figures) {
  const protocol::World& world = connection.world();
  if (const std::optional<protocol::Input> asked = talk.Build(figures)) {
    protocol::Input ask = sent;
    ask.MergeFrom(*asked);
    connection.Send(ask);
  }
  if (const Figure* npc = NpcIn(figures, talk.TakeMore())) {
    OpenUsual(*npc);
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
  if (const std::optional<protocol::Design> designed =
          design.Build(figures, world)) {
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
  if (const Figure* npc = NpcIn(figures, quest.TakeMore())) {
    OpenTrade(*npc);
  }
}

Menu::Choice Windows::BuildMenu(Link& connection, const protocol::Input& sent,
                                const std::vector<Figure>& figures,
                                const protocol::Inventory& shown,
                                Settings& settings, bool* reset_hotbar,
                                Hotbar& hotbar, const Input& input) {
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
                     !game_menu.helps() && menu.wants_view());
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
      if (skills.BuildPage(*page, hotbar, world)) {
        game_menu.Close();
        design.Open();
      }
      break;
    case MenuTab::kMap:
      land_map.BuildPage(*page, figures, input.wheel());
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
    case MenuTab::kSettings: {
      bool helps = game_menu.helps();
      choice = menu.BuildTab(*page, settings, &helps, reset_hotbar);
      game_menu.set_helps(helps);
      if (choice != Menu::Choice::kNothing) {
        game_menu.Close();
      }
      break;
    }
  }
  game_menu.End();
  if (ask) {
    connection.Send(*ask);
  }
  return choice;
}

}  // namespace nanommo
