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
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/platform/input.h"
#include "client/platform/key_table.h"
#include "client/render/picking.h"
#include "client/ui/chat_commands.h"
#include "client/ui/events_window.h"
#include "client/ui/game_menu.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/players_near.h"
#include "client/ui/theme.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {}  // namespace

Windows::Windows(const Content& content)
    : character(content),
      bag(content.items),
      item_previews(content.items),
      guild(content.guilds),
      trade(content.items),
      // Closed by default on a phone, where it covers most of the screen.
      chat(!TouchScreen()),
      talk(content),
      trainer(content.skills),
      merchant(content.items),
      herald(content.factions, content.campus),
      quest(content),
      quest_log(content),
      craft(content),
      skill_creator(content.skills),
      predicted_bag(content.items) {}

bool Windows::CloseTop() {
  if (game_menu.open() && game_menu.tab() == MenuTab::kSkills &&
      skill_creator.open()) {
    skill_creator.Close();
  } else if (game_menu.open()) {
    game_menu.Close();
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
  game_menu.Keys();
  if (!Writing() && !CommandHeld() && KeyPressed(Action::kBag)) {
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

void Windows::Meet(const Figure& player) {
  const std::string level = absl::Substitute(Tr("Level $0"), player.level);
  person.Open(player.name, player.guild.empty()
                               ? level
                               : absl::StrCat(level, ", ", player.guild));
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
  if (game_menu.showing() && game_menu.tab() == MenuTab::kSkills) {
    skill_creator.Render(renderer, content);
  }
  item_previews.Render(renderer);
}

Menu::Choice Windows::Build(Link& connection, const protocol::Input& sent,
                            const Company& company, const Content& content,
                            const Layout& layout,
                            const std::optional<protocol::ItemAction>& pick_up,
                            Settings& settings, bool* reset_hotbar,
                            Hotbar& hotbar, const Input& input) {
  const protocol::World& world = connection.world();
  const std::vector<Figure>& figures = company.figures;
  const bool under = game_menu.open();
  const bool events_apart = settings.ui.events && !layout.touch;
  if (events_apart && !under) {
    BuildEvents(connection.chat(), content, layout.events, !chat.open(),
                &settings.ui.events);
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
    for (const protocol::Friend& listed : connection.friends().friends()) {
      if (std::ranges::find(names, listed.name()) == names.end()) {
        names.push_back(listed.name());
      }
    }
    chat.set_names(std::move(names));
    std::vector<std::string> emotes;
    emotes.reserve(content.emotes.size());
    for (const auto& [id, emote] : content.emotes) {
      if (emote.seated() == skills::Emote::NOWHERE) {
        emotes.push_back(emote.name());
      }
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
    BuildMeetings(connection, sent, company);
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
          trade.Build(connection.trade(), connection.chat(),
                      static_cast<int64_t>(std::time(nullptr)))) {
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
  if (const std::optional<protocol::PartyAction> answer = party.Build(
          connection.party(), world.you(), layout.party, layout.party_foot,
          !layout.touch && !under, !under && !chat.open())) {
    protocol::Input ask = sent;
    *ask.mutable_party() = *answer;
    connection.Send(ask);
  }
  const Menu::Choice choice =
      BuildMenu(connection, sent, figures, content, shown, settings,
                reset_hotbar, hotbar, input);
  BuildPersonMenu(connection, sent);
  if (layout.touch && !under) {
    bool opens = false;
    menu.BuildTouchButtons(bag.mutable_visible(), &opens, layout.buttons);
    if (opens) {
      game_menu.Open();
    }
  }
  return choice;
}

void Windows::BuildPersonMenu(Link& connection, const protocol::Input& sent) {
  if (std::optional<std::string> name = chat.TakeNamedPlayer()) {
    person.Open(*std::move(name));
  }
  const protocol::Guild& yours = connection.guild();
  const auto& listed = connection.friends().friends();
  const auto them =
      std::ranges::find(listed, person.name(), &protocol::Friend::name);
  const std::optional<PersonMenu::Action> action =
      person.Build({.recruits = !yours.name().empty() &&
                                yours.rank() != protocol::RANK_MEMBER,
                    .listed = them != listed.end(),
                    .away = them != listed.end() && !them->online()});
  if (!action) {
    return;
  }
  protocol::Input ask = sent;
  if (PersonMenu::Ask(*action, person.name(), ask)) {
    connection.Send(ask);
  } else {
    game_menu.Close();
    chat.Begin(PersonMenu::Begun(*action, person.name()));
  }
}

void Windows::BuildMeetings(Link& connection, const protocol::Input& sent,
                            const Company& company) {
  const protocol::World& world = connection.world();
  if (const std::optional<protocol::Input> asked = talk.Build(company)) {
    protocol::Input ask = sent;
    ask.MergeFrom(*asked);
    connection.Send(ask);
  }
  if (const Figure* npc = NpcIn(company.figures, talk.TakeMore().value_or(0))) {
    OpenUsual(*npc);
  }
  if (const std::optional<protocol::Learn> learn =
          trainer.Build(company, world)) {
    protocol::Input ask = sent;
    *ask.mutable_learn() = *learn;
    connection.Send(ask);
  }
  if (const std::optional<protocol::Buy> bought =
          merchant.Build(company, connection.inventory())) {
    protocol::Input ask = sent;
    *ask.mutable_buy() = *bought;
    connection.Send(ask);
  }
  if (const std::optional<protocol::Input> heard = herald.Build(
          company, world.battle(), static_cast<int64_t>(std::time(nullptr)))) {
    protocol::Input ask = sent;
    ask.MergeFrom(*heard);
    connection.Send(ask);
  }
  if (const std::optional<protocol::Input> taken =
          quest.Build(company, connection.quests())) {
    protocol::Input ask = sent;
    ask.MergeFrom(*taken);
    connection.Send(ask);
  }
  if (const Figure* npc =
          NpcIn(company.figures, quest.TakeMore().value_or(0))) {
    OpenTrade(*npc);
  }
}

Menu::Choice Windows::BuildMenu(Link& connection, const protocol::Input& sent,
                                const std::vector<Figure>& figures,
                                const Content& content,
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
  const auto near = [&] {
    return PlayersNear(figures, Lands()[world.land()].battle);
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
      if (const std::optional<protocol::Input> given_up = quest_log.BuildPage(
              *page, connection.quests(), static_cast<int>(world.land()))) {
        asks().MergeFrom(*given_up);
      }
      break;
    case MenuTab::kSkills:
      if (skill_creator.open()) {
        if (const std::optional<protocol::Design> made =
                skill_creator.BuildPage(*page, health.level, hotbar, world)) {
          *asks().mutable_design() = *made;
        }
      } else if (skills.BuildPage(*page, hotbar, world)) {
        skill_creator.Open();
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
    case MenuTab::kParty:
      if (const std::optional<protocol::PartyAction> asked =
              party.BuildPage(*page, connection.party(), world.you(), near())) {
        *asks().mutable_party() = *asked;
      }
      break;
    case MenuTab::kGuild:
      if (const std::optional<protocol::GuildAction> asked = guild.BuildPage(
              *page, connection.guild(), world.you(), near(), shown.gold())) {
        *asks().mutable_guild() = *asked;
      }
      break;
    case MenuTab::kFriends: {
      const FriendsPage::Choice picked =
          friends.Build(*page, connection.friends(), near());
      if (picked.action) {
        *asks().mutable_friends() = *picked.action;
      }
      if (picked.person != nullptr) {
        person.Open(picked.person->name(),
                    absl::Substitute(Tr("Level $0"), picked.person->level()));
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
  ImGui::SetCursorScreenPos({page->min.x, page->max.y + Ui(12.0f)});
  DrawLastRefusal(connection.chat(), content);
  game_menu.End();
  if (ask) {
    connection.Send(*ask);
  }
  return choice;
}

}  // namespace nanommo
