// What's drawn over the world and under the windows.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "absl/strings/substitute.h"

#include "client/app/app.h"
#include "client/figures/bubbles.h"
#include "client/figures/combat_text.h"
#include "client/figures/nameplates.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/input.h"
#include "client/platform/touch.h"
#include "client/ui/announcements.h"
#include "client/ui/battle_board.h"
#include "client/ui/boss_bar.h"
#include "client/ui/compass.h"
#include "client/ui/looks/look.h"
#include "client/ui/looks/modern.h"
#include "client/ui/looks/plates.h"
#include "client/ui/map.h"
#include "client/ui/nerd_window.h"
#include "client/ui/quest_window.h"
#include "client/ui/theme.h"
#include "common/content/items.h"
#include "common/terrain/lands.h"

namespace nanommo {

void App::Announce(const protocol::Quests& quests, ImVec2 corner) {
  using Tone = Announcements::Tone;
  const double now = ImGui::GetTime();
  const world::Land& land = content_.world.lands(land_);
  const std::string land_name = LandTitle(Lands()[land_]);
  const std::string town =
      land.town().name().empty() ? "" : TownName(land.town().name());
  const auto you = std::ranges::find_if(renderer_.figures(), &Figure::you);
  const bool in_town = !town.empty() && terrain_ &&
                       you != renderer_.figures().end() &&
                       terrain_->InTown(you->position.x, you->position.z);
  if (arrival_due_ && !loading_.covering() &&
      you != renderer_.figures().end()) {
    arrival_due_ = false;
    town_gate_.Arrive(in_town);
    announcements_.Announce(
        in_town ? town : land_name,
        in_town ? absl::Substitute("$0, $1", land_name, session_.world_name())
                : session_.world_name(),
        Tone::kPlace);
  } else if (!arrival_due_ && town_gate_.Entered(in_town, now)) {
    announcements_.Announce(town, land_name, Tone::kPlace);
  }
  if (you != renderer_.figures().end() && you->level > 0) {
    const Milestones::News news =
        milestones_.Update(you->id, you->level, quests);
    for (const uint32_t id : news.quests) {
      if (const auto quest = content_.quests.find(id);
          quest != content_.quests.end()) {
        announcements_.Announce(NameOf(quest->second), Tr("Quest complete"),
                                Tone::kReached);
      }
    }
    if (news.level > 0) {
      announcements_.Announce(absl::Substitute(Tr("Level $0"), news.level),
                              you->name, Tone::kReached);
    }
  }
  announcements_.Update(now);
  constexpr float kDark = 0.4f;
  const std::array<float, 3>& sky = renderer_.atmosphere().sky;
  announcements_.Draw(corner, std::ranges::max(sky) < kDark);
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
  protocol::Mark here;
  here.set_land(static_cast<uint32_t>(land_));
  here.set_x(you->position.x);
  here.set_z(you->position.z);
  windows_.chat.Mark(here);
}

void App::FollowParty(const protocol::Party& party) {
  std::vector<uint32_t> ids;
  for (const protocol::PartyMember& member : party.members()) {
    ids.push_back(member.id());
  }
  windows_.land_map.set_party(std::move(ids));
}

void App::Learn(const protocol::World& world) {
  const std::vector<uint32_t> fresh = hotbar_.Know(world);
  if (fresh.empty()) {
    return;
  }
  if (looks::Modern()) {
    windows_.skills.Learned(fresh);
  } else {
    windows_.skills.Open(fresh);
  }
  for (const uint32_t id : fresh) {
    if (const auto skill = content_.skills.by_id.find(id);
        skill != content_.skills.by_id.end()) {
      announcements_.Announce(NameOf(skill->second), Tr("New skill"),
                              Announcements::Tone::kReached);
    }
  }
}

void App::DrawUnderMenu(Link& connection, const Terrain& terrain) {
  const protocol::World& world = connection.world();
  if (now_.dead) {
    windows_.game_menu.Close();
  }
  Learn(world);
  const std::optional<Vector3> pin = Pin();
  windows_.land_map.set_pin(
      pin ? std::optional<Place>(Place{.x = pin->x, .z = pin->z})
          : std::nullopt);
  FollowParty(connection.party());
  LandMap& land_map = windows_.land_map;
  land_map.Mark({.target = target_,
                 .destination = destination_,
                 .heading = Heading(renderer_.camera()),
                 .standards = now_.standards});
  if (const std::optional<Place> place = land_map.TakeWalk();
      place && terrain.Walkable(place->x, place->z)) {
    WalkTo(connection, terrain, place->x, place->z);
  }
  // Its line in the chat is under the menu.
  if (land_map.TakeShare()) {
    windows_.game_menu.Close();
    ShareMark();
  }
  if (windows_.game_menu.tab() == MenuTab::kSkills && !now_.layout.touch) {
    hotbar_.Build(renderer_.figures(), world, target_, target_player_,
                  windows_.game_menu.bar(), true);
  }
  if (hotbar_.TakeRearranged()) {
    settings_.ui.hotbar = hotbar_.Order();
  }
}

void App::DrawHud(Link& connection, const Terrain& terrain) {
  const Layout& layout = now_.layout;
  const protocol::World& world = connection.world();
  if (nerd_.open()) {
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
        static_cast<float>(interpolation_.Behind(GetTime()) * 1000.0);
    frame_.waiting = static_cast<int>(prediction_.pending());
    frame_.traffic = connection.traffic();
    nerd_.Add(frame_, GetTime());
  }
  if (nerd_.server_places()) {
    DrawServerPlaces(world, renderer_.figures(), terrain, renderer_.camera());
  }
  if (looks::Modern()) {
    looks::Stir(Busy(world), GetFrameTime());
    if (windows_.game_menu.open()) {
      DrawUnderMenu(connection, terrain);
      return;
    }
  }
  if (layout.touch) {
    DrawStick(TouchFingers(), layout.controls);
  }
  DrawNameplates(
      renderer_.figures(), renderer_.camera(), telegraphs_.shown(),
      connection.guild().war().enemy(), now_.rival_of,
      {.settings = settings_.ui.nameplates,
       .pointed = now_.pointed,
       .target = target_,
       .target_player = target_player_,
       .land = &terrain,
       .party = &connection.party(),
       .taken =
           looks::Drawn()
               ? looks::TakenBy(layout, connection.party().members_size() > 0)
               : std::vector<ImVec4>()});
  if (settings_.ui.bubbles) {
    DrawBubbles(bubbles_, renderer_.figures(), renderer_.camera());
  }
  DrawCombatText(combat_text_, renderer_.figures(), renderer_.camera());
  if (now_.pointed_item) {
    if (const auto item =
            content_.items.by_id.find(now_.pointed_item->stack().item());
        item != content_.items.by_id.end()) {
      ImGui::SetTooltip(
          "%s",
          NameOf(item->second, CountOf(now_.pointed_item->stack())).c_str());
    }
  }
  // Over the nameplates, and under the windows.
  if (death_screen_.Build(now_.dead, world.respawn())) {
    protocol::Input respawn = sent_;
    respawn.set_respawn(true);
    connection.Send(respawn);
  }
  const std::optional<Vector3> pin = Pin();
  windows_.land_map.set_pin(
      pin ? std::optional<Place>(Place{.x = pin->x, .z = pin->z})
          : std::nullopt);
  if (layout.compass_shown) {
    DrawCompass(Heading(renderer_.camera()),
                CompassMarks(renderer_.figures(), land_, target_, destination_,
                             now_.standards, pin),
                layout.compass);
  }
  Announce(connection.quests(),
           {layout.announcements.x, layout.announcements.y});
  if (layout.touch &&
      player_frame_.Draw(renderer_.figures(), world, layout.player_frame)) {
    windows_.character.Toggle();
  }
  if (target_frame_.Draw(renderer_.figures(), target_, target_player_,
                         layout.target_frame, content_.monsters,
                         telegraphs_.shown()) &&
      layout.touch) {
    LetGo();
  }
  float bar = 0.0f;
  if (now_.board) {
    bar = DrawBattleBoard(world.battle(), content_, layout.board);
  }
  // The woodcut's target has a boss's phases on it.
  if (const Figure* boss = ShownBoss(renderer_.figures(), target_);
      boss != nullptr && !(looks::Drawn() && boss->id == target_)) {
    // Which is where it goes until there's one.
    const bool free = looks::Drawn() && target_ == 0 && target_player_ == 0;
    DrawBossBar(*boss, content_.monsters,
                free ? layout.target_frame : layout.boss_bar,
                layout.touch || free ? 0.0f : bar);
  }
  Learn(world);
  windows_.skills.Build(hotbar_, world);
  if (const std::optional<uint32_t> skill =
          layout.touch ? hotbar_.BuildArcs(renderer_.figures(), world, target_,
                                           target_player_, layout.controls)
                       : hotbar_.Build(renderer_.figures(), world, target_,
                                       target_player_, layout.hotbar)) {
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
  if (looks::Modern() && !layout.touch) {
    const Box& skills = hotbar_.box();
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    looks::Dusk({skills.min.x - Ui(170.0f), skills.min.y - Ui(120.0f)},
                {skills.max.x + Ui(170.0f), screen.y}, {0.5f, 0.9f},
                0.35f + 0.27f * looks::Stirred());
  }
  if (!layout.touch &&
      player_frame_.DrawBeside(renderer_.figures(), world, hotbar_.box())) {
    windows_.character.Toggle();
  }
  LandMap& land_map = windows_.land_map;
  FollowParty(connection.party());
  // A land can keep its map to itself, as Campus Martius does.
  const bool mapped = Lands()[land_].minimap;
  const bool minimap = mapped && settings_.ui.minimap;
  if (minimap &&
      land_map.DrawMinimap(renderer_.figures(), target_, destination_,
                           Heading(renderer_.camera()),
                           settings_.ui.minimap_turns ? MinimapTurn::kWithCamera
                                                      : MinimapTurn::kNorthUp,
                           layout.minimap.min, layout.minimap_radius,
                           now_.standards)) {
    windows_.map_open = !windows_.map_open;
  }
  const float under = minimap ? land_map.minimap_bottom() : 0.0f;
  const float right = layout.minimap.max.x - Ui(6.0f);
  if (!layout.touch) {
    if (DrawQuestTracker(content_, connection.quests(), {right, under},
                         false)) {
      windows_.quest_log.Open();
    }
  } else if (!windows_.chat.open() &&
             DrawQuestTracker(content_, connection.quests(), layout.quests,
                              true)) {
    windows_.quest_log.Open();
  }
  bool map_held = mapped && IsKeyDown(KEY_TAB) && !Typing();
  windows_.map_open = windows_.map_open && mapped;
  if (const std::optional<Place> place = land_map.DrawMap(
          renderer_.figures(), target_, destination_,
          Heading(renderer_.camera()),
          windows_.map_open ? &windows_.map_open : &map_held, now_.standards);
      place) {
    // The map shows the land from above, and a castle's rooms by its ground.
    if (const std::optional<Position> to =
            terrain.Standing(PositionOf(*place))) {
      WalkTo(connection, terrain, *to);
    }
  }
  // /loc, or a click on where you stand under the map, puts it in the line.
  const bool share = land_map.TakeShare();
  if (windows_.chat.TakeMarkAsked() || share) {
    ShareMark();
  }
}

std::optional<Vector3> App::Pin() {
  // A second click on a mark takes its pin away.
  if (std::optional<protocol::Mark> clicked = windows_.chat.TakePin()) {
    const bool again =
        pin_ && pin_->SerializeAsString() == clicked->SerializeAsString();
    pin_.reset();
    if (!again) {
      pin_ = *std::move(clicked);
      windows_.map_open =
          windows_.map_open || static_cast<int>(pin_->land()) == land_;
    }
  }
  if (!pin_ || static_cast<int>(pin_->land()) != land_) {
    return std::nullopt;
  }
  const Vector3 at{pin_->x(), 0.0f, pin_->z()};
  // In meters.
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
