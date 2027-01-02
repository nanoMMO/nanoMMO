#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "absl/strings/substitute.h"

#include "client/app/app.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/input.h"
#include "client/platform/key_table.h"
#include "client/platform/touch.h"
#include "client/render/picking.h"
#include "client/scenery/terminals.h"
#include "client/ui/announcements.h"
#include "client/ui/battle_board.h"
#include "client/ui/boss_bar.h"
#include "client/ui/bubbles.h"
#include "client/ui/combat_text.h"
#include "client/ui/compass.h"
#include "client/ui/craft_window.h"
#include "client/ui/drop_names.h"
#include "client/ui/guild_window.h"
#include "client/ui/key_prompt.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/plates.h"
#include "client/ui/map.h"
#include "client/ui/nameplates.h"
#include "client/ui/nerd_window.h"
#include "client/ui/node_name.h"
#include "client/ui/potion_slot.h"
#include "client/ui/quest_window.h"
#include "client/ui/theme.h"
#include "common/content/dungeon.h"
#include "common/content/grip.h"
#include "common/content/items.h"
#include "common/content/resources.h"
#include "common/content/seats.h"
#include "common/content/skills.h"
#include "common/protocol/drops.h"
#include "common/terrain/lands.h"
#include "server/world/inventory.h"

namespace nanommo {

namespace {

// Meters from the player at which the name of a plant or a crystal is gone, and
// over which it fades, with the pointer on it and for the F key.
constexpr float kNodeNamed = 12.0f;
constexpr float kNodeFades = 3.0f;
constexpr float kPromptFades = 0.5f;

std::string NameOf(const Seat& seat) {
  switch (seat.kind) {
    case Seat::Kind::kChair:
      // Translators: The F key beside a chair at a table, after "Sit".
      return Tr("Chair");
    case Seat::Kind::kThrone:
      return Tr("Throne");
    case Seat::Kind::kBench:
      break;
  }
  return Tr("Bench");
}

}  // namespace

void App::Announce(const protocol::Quests& quests, const protocol::Guild& guild,
                   const Box& place) {
  using Tone = Announcements::Tone;
  const double now = ImGui::GetTime();
  const std::string land_name = LandTitle(Lands()[land_]);
  const std::string town =
      own_land_.town().name().empty() ? "" : TownName(own_land_.town().name());
  const auto you = std::ranges::find_if(renderer_.figures(), &Figure::you);
  const bool in_town = !town.empty() && terrain_ &&
                       you != renderer_.figures().end() &&
                       terrain_->InTown(you->position.x, you->position.z);
  const bool at_crossing =
      terrain_ && you != renderer_.figures().end() &&
      terrain_->AtCrossing(you->position.x, you->position.z);
  const std::string where = in_town ? town
                            : at_crossing
                                ? CrossingName(own_land_.crossing().name())
                                : "";
  if (arrival_due_ && !loading_.covering() &&
      you != renderer_.figures().end()) {
    arrival_due_ = false;
    town_gate_.Arrive(in_town);
    crossing_gate_.Arrive(at_crossing);
    announcements_.Announce(
        where.empty() ? land_name : where,
        where.empty()
            ? session_.world_name()
            : absl::Substitute("$0, $1", land_name, session_.world_name()),
        Tone::kPlace);
  } else if (!arrival_due_) {
    const bool entered = town_gate_.Entered(in_town, now);
    if (crossing_gate_.Entered(at_crossing, now) || entered) {
      announcements_.Announce(where, land_name, Tone::kPlace);
    }
  }
  if (you != renderer_.figures().end() && you->level > 0) {
    const Milestones::News news =
        milestones_.Update(you->id, you->level, quests);
    for (const uint32_t id : news.quests) {
      if (const auto quest = content_.quests.find(id);
          quest != content_.quests.end()) {
        announcements_.Announce(NameOf(quest->second), Tr("Quest complete"),
                                Tone::kReached);
        renderer_.QuestDone(quest->second.giver(), now_.here);
      }
    }
    if (news.level > 0) {
      announcements_.Announce(absl::Substitute(Tr("Level $0"), news.level),
                              you->name, Tone::kReached);
    }
  }
  if (war_news_.Started(guild.war())) {
    // Translators: Two guilds, as a war between them starts.
    announcements_.Announce(
        absl::Substitute(Tr("$0 vs $1"), guild.name(), guild.war().enemy()),
        Tr("Guild war"), Tone::kReached);
  }
  if (war_news_.Decided(guild)) {
    const protocol::GuildWar& war = guild.last_war();
    // Translators: The kills of both sides in a guild war that is over.
    announcements_.Announce(
        ResultOf(war),
        absl::Substitute(Tr("$0 to $1 against $2"), war.kills(),
                         war.enemy_kills(), war.enemy()),
        war.kills() > war.enemy_kills() ? Tone::kReached : Tone::kPlace);
  }
  announcements_.Update(now);
  announcements_.Draw(place);
}

bool App::Busy(const protocol::World& world) const {
  const auto you = std::ranges::find_if(renderer_.figures(), &Figure::you);
  const ImVec2 mouse = ImGui::GetIO().MousePos;
  const Box& bar = hotbar_.box();
  return target_ != 0 || target_player_ != 0 || !world.cooldowns().empty() ||
         (you != renderer_.figures().end() && you->health < you->max_health) ||
         ImGui::GetDragDropPayload() != nullptr ||
         (mouse.x > bar.min.x && mouse.x < bar.max.x && mouse.y > bar.min.y &&
          mouse.y < bar.max.y);
}

void App::ShareMark() {
  const auto you = std::ranges::find_if(renderer_.figures(), &Figure::you);
  if (you == renderer_.figures().end()) {
    return;
  }
  const Place& middle = Lands()[land_].middle;
  protocol::Mark here;
  here.set_land(static_cast<uint32_t>(land_));
  here.set_x(you->position.x - middle.x);
  here.set_z(you->position.z - middle.z);
  windows_.chat.Mark(here);
}

void App::FollowParty(const protocol::Party& party) {
  constexpr int kNowhere = -1;
  std::vector<looks::Comrade> comrades;
  for (const protocol::PartyMember& member : party.members()) {
    comrades.push_back({.id = member.id(),
                        .name = member.name(),
                        .land = member.has_at()
                                    ? static_cast<int>(member.at().land())
                                    : kNowhere,
                        .at = {.x = member.at().x(), .z = member.at().z()}});
  }
  windows_.land_map.set_party(std::move(comrades));
}

void App::Learn(const protocol::World& world) {
  const std::vector<uint32_t> fresh = hotbar_.Know(world);
  if (fresh.empty()) {
    return;
  }
  windows_.skills.Learned(fresh);
  for (const uint32_t id : fresh) {
    if (IsDesigned(id) || IsMade(id)) {
      hotbar_.Add(id);
    }
    if (const skills::Skill* skill = hotbar_.Find(id);
        skill != nullptr && EmoteOf(id) == 0) {
      announcements_.Announce(NameOf(*skill), Tr("New skill"),
                              Announcements::Tone::kReached);
    }
  }
}

void App::DrawUnderMenu(Link& connection) {
  const protocol::World& world = connection.world();
  Learn(world);
  MarkOnMaps(connection.quests());
  FollowParty(connection.party());
  LandMap& land_map = windows_.land_map;
  land_map.Mark({.target = target_,
                 .destination = destination_,
                 .heading = Heading(renderer_.camera()),
                 .standards = now_.standards});
  if (const Figure* npc = NpcIn(renderer_.figures(), land_map.TakeNpc())) {
    Greet(connection, *npc);
  }
  if (windows_.game_menu.tab() == MenuTab::kMap) {
    ReachForNpc(connection);
  }
  if (const std::optional<Place> place = land_map.TakeWalk()) {
    Position at = PositionOf(*place);
    const auto you = std::ranges::find_if(renderer_.figures(), &Figure::you);
    if (land_map.indoors() && you != renderer_.figures().end()) {
      at.storey = you->storey;
    }
    const Gate* gate =
        at.storey == 0 ? GateInReach(land_, place->x, place->z) : nullptr;
    if (gate != nullptr) {
      GoThrough(connection, *gate);
    } else if (const auto to = StandingOnMap(*ground_, at)) {
      WalkTo(connection, *to);
    }
  }
  if (windows_.game_menu.tab() == MenuTab::kSkills && !now_.layout.touch) {
    hotbar_.Build(input_, renderer_.figures(), world, target_, target_player_,
                  windows_.game_menu.bar(), true);
  }
  if (hotbar_.TakeRearranged()) {
    settings_.ui.hotbar = hotbar_.Order();
  }
}

void App::CountFrame(Link& connection) {
  const protocol::World& world = connection.world();
  frame_.took = GetFrameTime();
  frame_.work = renderer_.work();
  frame_.figures = static_cast<int>(renderer_.figures().size());
  frame_.width = GetRenderWidth();
  frame_.height = GetRenderHeight();
  frame_.online = !session_.offline();
  frame_.players = world.players_size();
  frame_.monsters = world.monsters_size();
  frame_.held = world.held_players_size() + world.held_monsters_size();
  frame_.sent = world.sent();
  frame_.round_trip = round_trip_.milliseconds();
  frame_.behind =
      static_cast<float>(interpolation_.Delay(window_.now()) * 1000.0);
  frame_.wait = interpolation_.Wait();
  frame_.waiting = static_cast<int>(prediction_.pending());
  frame_.traffic = connection.traffic();
  if (nerd_.Add(frame_, GetTime()) && numbers_file_ != nullptr) {
    std::ofstream(numbers_file_) << Listed(nerd_.numbers(), frame_);
  }
}

void App::DrawTouchControls(float dash_cooling) const {
  const Layout& layout = now_.layout;
  DrawStick(input_.fingers(), layout.controls);
  if (swims_ || prediction_.flies()) {
    DrawSwimDiscs(input_.fingers(), layout.controls);
  } else {
    DrawMoveDiscs(input_.fingers(), layout.controls, dash_cooling);
  }
}

void App::DrawOverWorld(Link& connection, const Terrain& terrain) {
  const Layout& layout = now_.layout;
  looks::DrawPlates(
      renderer_.figures(), renderer_.camera(), telegraphs_.shown(),
      Enemies(connection),
      {.settings = settings_.ui.nameplates,
       .pointed = now_.pointed,
       .target = target_,
       .target_player = target_player_,
       .land = &terrain,
       .party = &connection.party(),
       .taken = looks::TakenBy(layout, connection.party().members_size() > 0),
       .battle = Lands()[land_].battle});
  crystal_.Follow(renderer_.figures(), now_.dead ? 0 : target_,
                  now_.dead ? 0 : target_player_, window_.step());
  crystal_.Draw(ImGui::GetBackgroundDrawList(), renderer_.camera());
  if (settings_.ui.bubbles) {
    const bool target = target_ != 0 || target_player_ != 0;
    DrawBubbles(bubbles_, renderer_.figures(), renderer_.camera(),
                target ? layout.target_frame : Box());
  }
  DrawCombatText(combat_text_, renderer_.figures(), renderer_.camera(),
                 death_screen_.numbers());
  DrawDropNames(
      renderer_.drops(), renderer_.drop_models(), renderer_.camera(), now_.here,
      now_.pointed_drop ? std::optional(now_.pointed_drop->id) : std::nullopt,
      content_.items, death_screen_.numbers());
}

void App::OfferKey(Link& connection) {
  const Layout& layout = now_.layout;
  const Vector2 over =
      layout.touch
          ? Vector2{(layout.player_frame.min.x + layout.player_frame.max.x) /
                        2.0f,
                    layout.player_frame.min.y - Ui(12.0f)}
          : Vector2{layout.hotbar.x, HealthTop(hotbar_.box()) - Ui(10.0f)};
  const bool used = !input_.Typing() && KeyPressed(Action::kUse);
  const bool talks = windows_.Answers();
  now_.answers = talks && used;
  const bool pressed = used && !talks && !now_.dead;
  const bool free = !now_.dead && !talks;
  const std::optional<int> to = talks ? std::nullopt : threshold_.Offered();
  const std::optional<int> near = !to && free && glass_.idle()
                                      ? TerminalNear(own_land_, now_.here)
                                      : std::nullopt;
  const uint32_t device =
      !to && !near && free ? DeviceNear(connection.world()) : 0;
  PickUp(pressed && !to && !near && device == 0);
  ReachForNode(connection);
  ReachForNpc(connection);
  ReachForAnimal(connection);
  const Figure* npc = !to && !near && device == 0 ? NpcBeside() : nullptr;
  const Seat* seat = !to && !near && free && device == 0 && now_.reached.empty()
                         ? SeatBeside(connection.world())
                         : nullptr;
  if (seat != nullptr && npc != nullptr) {
    const auto away = [this](float x, float z) {
      return std::hypot(x - now_.here.x, z - now_.here.z);
    };
    if (away(npc->position.x, npc->position.z) < away(seat->at.x, seat->at.z)) {
      seat = nullptr;
    } else {
      npc = nullptr;
    }
  }
  uint32_t offered = 0;
  if (to) {
    const Gate* gate = GateBetween(land_, *to);
    const bool opens = gate != nullptr && Opens(*gate, flags_);
    const bool clicked = DrawPrompt(Lands()[*to], opens, over, layout.touch);
    if (gate != nullptr && (clicked || pressed)) {
      GoThrough(connection, *gate);
    }
  } else if (near) {
    // Translators: The F key with a hand laid on something, which "Standing
    // glass" follows.
    const std::string verb = Tr("Touch");
    // Translators: The name of a frame of dark metal around a pane of black
    // glass, which stands in the wild.
    const std::string name = Tr("Standing glass");
    if (DrawKeyPrompt("Glass", verb, name, over, layout.touch) || pressed) {
      Touch(*near);
    }
  } else if (device != 0) {
    const auto cleared =
        static_cast<int>(connection.world().dungeon().cleared());
    const auto nth = static_cast<int>(device) - 1;
    const bool bell =
        own_land_.stages(cleared).devices(nth).kind() == dungeon::Device::BELL;
    // Translators: The F key at a bell, which "Bell" follows.
    const std::string verb = bell ? Tr("Toll") : Tr("Light");
    const std::string name = bell ? Tr("Bell") : Tr("Brazier");
    if (DrawKeyPrompt("Device", verb, name, over, layout.touch) || pressed) {
      protocol::Input use = sent_;
      use.set_use(device);
      connection.Send(use);
    }
  } else if (npc != nullptr) {
    const std::string verb = npc->animal
                                 // Translators: The F key beside a cat or a
                                 // dog, with the pet's name after it.
                                 ? Tr("Pet")
                                 // Translators: The F key beside someone, whose
                                 // name follows, as "Storyteller".
                                 : Tr("Talk to");
    if (DrawKeyPrompt("Npc", verb, npc->name, over, layout.touch) || pressed) {
      Greet(connection, *npc);
    }
  } else if (seat != nullptr) {
    // Translators: The F key beside a place to sit, whose name follows.
    const std::string verb = Tr("Sit");
    if (DrawKeyPrompt("Seat", verb, NameOf(*seat), over, layout.touch) ||
        pressed) {
      protocol::Input sit = sent_;
      sit.set_sit(seat->id);
      connection.Send(sit);
      destination_.reset();
    }
  } else if (now_.reached.empty() && free) {
    offered = OfferHarvest(connection, pressed);
  }
  if (now_.pointing == Pointing::kTerminal) {
    CentredTooltip(Tr("Standing glass"), {});
  } else if (now_.pointed_node && now_.pointed_node->node != offered) {
    NameNode(connection, *now_.pointed_node, /*key=*/false);
  }
}

const Seat* App::SeatBeside(const protocol::World& world) const {
  const std::vector<Figure>& figures = renderer_.figures();
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end() || now_.dead || world.seat() != 0 || target_ != 0 ||
      target_player_ != 0 || you->riding || you->harvesting != 0 || swims_ ||
      prediction_.flies()) {
    return nullptr;
  }
  std::set<uint32_t> taken;
  for (const Figure& figure : figures) {
    if (SitsOnSeat(content_.emotes, figure.emote)) {
      taken.insert(SeatAt(seats_,
                          {.x = figure.position.x, .z = figure.position.z},
                          figure.storey));
    }
  }
  return NearestSeat(seats_, {.x = now_.here.x, .z = now_.here.z}, you->storey,
                     kSeatReach, taken);
}

const Figure* App::NpcBeside() const {
  const std::vector<Figure>& figures = renderer_.figures();
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end() || now_.dead || !now_.reached.empty() ||
      target_ != 0 || target_player_ != 0 || petting_ != 0 ||
      windows_.TalksTo() != 0 || you->harvesting != 0 || swims_ ||
      prediction_.flies()) {
    return nullptr;
  }
  return NearestNpc(figures, *you, kGreetReach);
}

uint32_t App::DeviceNear(const protocol::World& world) const {
  const auto cleared = static_cast<int>(world.dungeon().cleared());
  if (!world.has_dungeon() || cleared >= own_land_.stages_size()) {
    return 0;
  }
  return DeviceBy(own_land_.stages(cleared), world.dungeon().lit(), now_.here.x,
                  now_.here.z);
}

uint32_t App::OfferHarvest(Link& connection, bool pressed) {
  const protocol::Harvesting& harvesting = connection.world().harvesting();
  const auto you = std::ranges::find_if(renderer_.figures(), &Figure::you);
  if (you == renderer_.figures().end() || you->storey != 0 || swims_ ||
      prediction_.flies()) {
    return 0;
  }
  const std::optional<Harvestable> node =
      harvesting.takes() > 0 ? renderer_.NodeOf(you->harvesting)
                             : renderer_.NearestNode(now_.here, kPromptReach);
  if (!node) {
    return 0;
  }
  const auto found = content_.resources.find(node->resource);
  if (found == content_.resources.end()) {
    return 0;
  }
  if (harvesting.takes() > 0) {
    DrawMakingBar(static_cast<float>(harvesting.done()) /
                      static_cast<float>(harvesting.takes()),
                  NameOf(found->second));
    return node->node;
  }
  // In a fight the name would lie over the player and the foe.
  if (target_ == 0 && target_player_ == 0) {
    NameNode(connection, *node, !now_.layout.touch);
  }
  if (pressed) {
    Harvest(connection, node->node);
  }
  return node->node;
}

void App::NameNode(Link& connection, const Harvestable& node, bool key) const {
  const auto found = content_.resources.find(node.resource);
  if (found == content_.resources.end()) {
    return;
  }
  const resources::Resource& resource = found->second;
  const float away =
      std::hypot(node.at.x - now_.here.x, node.at.z - now_.here.z);
  NodeName shown{.top = node.at, .name = NameOf(resource), .key = key};
  shown.top.y += node.size;
  if (now_.pointed_node && now_.pointed_node->node == node.node) {
    shown.shown = std::clamp((kNodeNamed - away) / kNodeFades, 0.0f, 1.0f);
    const items::Item* tool = FirstToolOf(content_.items, resource.tool());
    const bool lacks = !resource.tool().empty() && tool != nullptr &&
                       ToolIn(content_.items, connection.inventory(),
                              resource.tool()) == nullptr;
    shown.note =
        lacks
            // Translators: $0 is a tool, as "a Pickaxe".
            ? absl::Substitute(Tr("You need $0"), NameOf(*tool, 1))
            // Translators: $0 is a profession, as "Mining".
            : absl::Substitute(Tr("$0, level $1"),
                               NameOf(resource.profession()), resource.level());
  } else {
    shown.shown = std::clamp((kPromptReach - away) / kPromptFades, 0.0f, 1.0f);
  }
  DrawNodeName(shown, renderer_.camera());
}

void App::MarkOnMaps(const protocol::Quests& quests) {
  LandMap& land_map = windows_.land_map;
  land_map.set_quests(PlacesToVisit(content_, quests, land_));
  land_map.set_haunts(haunts_.In(*terrain_, land_, quests));
  const std::optional<Vector3> pin = Pin();
  land_map.set_pin(pin ? std::optional<Place>(Place{.x = pin->x, .z = pin->z})
                       : std::nullopt);
}

void App::DrawMarkedCompass(const protocol::Quests& quests) {
  const Layout& layout = now_.layout;
  MarkOnMaps(quests);
  if (!layout.compass_shown) {
    return;
  }
  const std::vector<Place> to_visit = PlacesToVisit(content_, quests, land_);
  DrawCompass(Heading(renderer_.camera()),
              CompassMarks(renderer_.figures(),
                           {.land = land_,
                            .target = target_,
                            .destination = destination_,
                            .pin = Pin(),
                            .standards = now_.standards,
                            .to_visit = to_visit,
                            .haunts = haunts_.In(*terrain_, land_, quests)}),
              layout.compass);
}

void App::DrawFrames(Link& connection) {
  const Layout& layout = now_.layout;
  const protocol::World& world = connection.world();
  if (layout.touch && !now_.dead &&
      DrawPlayerOnTouch(renderer_.figures(), world, layout.player_frame)) {
    windows_.game_menu.Open(MenuTab::kCharacter);
  }
  const std::vector<Figure>& figures = renderer_.figures();
  const Figure* boss = ShownBoss(figures, target_);
  if (boss != nullptr && boss->id == target_) {
    boss = nullptr;
  }
  if (std::ranges::any_of(figures, [&](const Figure& figure) {
        return Picked(figure, target_, target_player_);
      })) {
    if (DrawTargetFrame(figures, target_, target_player_, layout.target_frame,
                        content_.monsters, telegraphs_.shown(),
                        Lands()[land_].battle ? &content_.factions : nullptr,
                        boss, layout.boss_bar) &&
        layout.touch) {
      LetGo();
    }
  } else if (boss != nullptr) {
    DrawBossBar(*boss, content_.monsters, layout.target_frame);
  }
  switch (now_.board) {
    case Board::kNone:
      break;
    case Board::kBattle:
      DrawBattleBoard(world.battle(), content_, now_.rival_of, layout.board,
                      layout.touch);
      break;
    case Board::kDungeon:
      DrawDungeonBoard(world.dungeon(), own_land_, layout.board);
      break;
    case Board::kGuildWar:
      DrawWarBoard(connection.guild(),
                   windows_.guild.WarLeft(connection.guild().war()),
                   layout.board);
      break;
  }
}

void App::BuildHotbar(Link& connection) {
  const Layout& layout = now_.layout;
  const protocol::World& world = connection.world();
  hotbar_.Hold(GripOf(content_.items, world.inventory().worn()));
  const Figure* foe = FoeAtHand(connection);
  const uint32_t target = foe != nullptr && foe->monster ? foe->id : target_;
  const uint32_t target_player =
      foe != nullptr && !foe->monster ? foe->id : target_player_;
  std::optional<uint32_t> skill;
  if (!layout.touch) {
    skill = hotbar_.Build(input_, renderer_.figures(), world, target,
                          target_player, layout.hotbar);
  } else if (!swims_ && !prediction_.flies()) {
    skill = hotbar_.BuildArcs(input_.fingers(), renderer_.figures(), world,
                              target, target_player, layout.controls);
  }
  const skills::Skill* used = skill ? hotbar_.Find(*skill) : nullptr;
  if (foe != nullptr && used != nullptr && NeedsTarget(used->effect())) {
    Aim(*foe);
    sent_.set_target(target_);
    sent_.set_target_player(target_player_);
  }
  if (skill == content_.skills.attack) {
    attack_due_ = true;
  } else if (skill) {
    protocol::Input use = sent_;
    if (const uint32_t emote = EmoteOf(*skill); emote != 0) {
      use.set_emote(emote);
    } else {
      use.set_skill(*skill);
      destination_.reset();
    }
    connection.Send(use);
  }
  if (hotbar_.TakeRearranged()) {
    settings_.ui.hotbar = hotbar_.Order();
  }
}

void App::OfferPotion(const Link& connection) {
  const std::vector<Figure>& figures = renderer_.figures();
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end()) {
    return;
  }
  const std::optional<items::Stack> potion = PotionShown(
      content_.items, connection.inventory(), you->max_health - you->health);
  bool drinks = !input_.Typing() && KeyPressed(Action::kDrink);
  if (!now_.layout.touch) {
    drinks |= BuildPotionSlot(content_.items, potion, hotbar_.box());
  } else if (potion) {
    const bool held = input_.fingers().Held(kDrinkButton);
    DrawPotionDisc(*potion, now_.layout.controls.drink, held);
    drinks |= input_.fingers().Pressed(kDrinkButton);
  }
  if (drinks) {
    now_.item_action.emplace().set_drink(true);
  }
}

bool App::HasPotion() const {
  const Link* connection = session_.connection();
  return connection != nullptr &&
         PotionShown(content_.items, connection->inventory(), 1).has_value();
}

void App::DrawMinimapAndQuests(Link& connection) {
  const Layout& layout = now_.layout;
  LandMap& land_map = windows_.land_map;
  const bool mapped = Lands()[land_].minimap;
  const bool minimap = mapped && settings_.ui.minimap;
  if (minimap &&
      land_map.DrawMinimap(renderer_.figures(), target_, destination_,
                           Heading(renderer_.camera()),
                           settings_.ui.minimap_turns ? MinimapTurn::kWithCamera
                                                      : MinimapTurn::kNorthUp,
                           layout.minimap.min, layout.minimap_radius,
                           now_.standards)) {
    windows_.game_menu.Open(MenuTab::kMap);
  }
  const float under = minimap ? land_map.minimap_bottom() : 0.0f;
  // The smoke of the quests ends where that of the minimap does.
  const float right = layout.minimap.max.x - Ui(15.0f);
  if (!layout.touch) {
    if (DrawQuestTracker(content_, connection.quests(), land_, {right, under},
                         false, layout.one_quest)) {
      windows_.game_menu.Open(MenuTab::kQuests);
    }
  } else if (!windows_.chat.open() &&
             DrawQuestTracker(content_, connection.quests(), land_,
                              layout.quests, true, layout.one_quest)) {
    windows_.game_menu.Open(MenuTab::kQuests);
  }
}

void App::DrawHud(Link& connection, const Terrain& terrain) {
  const Layout& layout = now_.layout;
  const protocol::World& world = connection.world();
  if (nerd_.open() || numbers_file_ != nullptr) {
    CountFrame(connection);
  }
  if (nerd_.server_places()) {
    DrawServerPlaces(world, renderer_.figures(), terrain, renderer_.camera());
  }
  looks::Stir(Busy(world), window_.step());
  if (windows_.game_menu.open()) {
    DrawUnderMenu(connection);
    return;
  }
  const float cooldown = terrain.shape().dash.cooldown;
  const float dash_cooling =
      cooldown > 0.0f ? prediction_.dash().cooldown / cooldown : 0.0f;
  // Riders don't dash, which leaves them the line under the health.
  const bool winged = prediction_.pace().wings.lasts > 0.0f;
  if (layout.touch && !now_.dead) {
    DrawTouchControls(dash_cooling);
  }
  DrawOverWorld(connection, terrain);
  OfferKey(connection);
  if (death_screen_.Build(now_.dead, world.respawn(),
                          !input_.Typing() && KeyPressed(Action::kUse))) {
    protocol::Input respawn = sent_;
    respawn.set_respawn(true);
    connection.Send(respawn);
  }
  DrawMarkedCompass(connection.quests());
  Announce(connection.quests(), connection.guild(), layout.announcements);
  DrawFrames(connection);
  Learn(world);
  if (!now_.dead) {
    BuildHotbar(connection);
    OfferPotion(connection);
  }
  if (!layout.touch && !now_.dead &&
      DrawPlayerOverHotbar(
          renderer_.figures(), world, hotbar_.box(),
          1.0f - (winged ? prediction_.tired() : dash_cooling))) {
    windows_.game_menu.Open(MenuTab::kCharacter);
  }
  FollowParty(connection.party());
  DrawMinimapAndQuests(connection);
  if (windows_.chat.TakeMarkAsked()) {
    ShareMark();
  }
}

std::optional<Vector3> App::Pin() {
  if (std::optional<protocol::Mark> clicked = windows_.chat.TakePin()) {
    const bool again =
        pin_ && pin_->SerializeAsString() == clicked->SerializeAsString();
    pin_.reset();
    if (!again) {
      pin_ = *std::move(clicked);
      if (static_cast<int>(pin_->land()) == land_) {
        windows_.game_menu.Open(MenuTab::kMap);
      }
    }
  }
  if (!pin_ || static_cast<int>(pin_->land()) != land_) {
    return std::nullopt;
  }
  const Place& middle = Lands()[land_].middle;
  const Vector3 at{pin_->x() + middle.x, 0.0f, pin_->z() + middle.z};
  // Meters.
  constexpr float kReached = 4.0f;
  if (const auto you = std::ranges::find_if(renderer_.figures(), &Figure::you);
      you != renderer_.figures().end() &&
      std::hypot(you->position.x - at.x, you->position.z - at.z) < kReached) {
    pin_.reset();
    return std::nullopt;
  }
  return at;
}

}  // namespace nanommo
