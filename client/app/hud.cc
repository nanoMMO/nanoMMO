// What's drawn over the world and under the windows.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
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
#include "client/ui/battle_board.h"
#include "client/ui/boss_bar.h"
#include "client/ui/compass.h"
#include "client/ui/map.h"
#include "client/ui/nerd_window.h"
#include "client/ui/quest_window.h"
#include "client/ui/theme.h"
#include "common/content/items.h"
#include "common/terrain/lands.h"

namespace nanommo {

void App::Proclaim() {
  const double now = ImGui::GetTime();
  if (arrival_due_ && !loading_.covering()) {
    arrival_due_ = false;
    proclamation_.Proclaim(
        absl::Substitute(Tr("The $0"), LandName(Lands()[land_].name)),
        session_.world_name(), Proclamation::Tone::kPlace, now);
  }
  const auto you = std::ranges::find_if(renderer_.figures(), &Figure::you);
  // A character we've just become starts at the level they have.
  if (you != renderer_.figures().end() && you->level > 0) {
    if (you->id != level_of_) {
      level_of_ = you->id;
    } else if (you->level > level_seen_) {
      proclamation_.Proclaim(absl::Substitute(Tr("Level $0"), you->level),
                             you->name, Proclamation::Tone::kLevel, now);
    }
    level_seen_ = you->level;
  }
  proclamation_.Draw(now);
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
  if (layout.touch) {
    DrawStick(TouchFingers(), layout.controls);
  }
  DrawNameplates(renderer_.figures(), renderer_.camera(), telegraphs_.shown(),
                 connection.guild().war().enemy(), now_.rival_of,
                 {.settings = settings_.ui.nameplates,
                  .pointed = now_.pointed,
                  .target = target_,
                  .target_player = target_player_});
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
  Proclaim();
  if (layout.touch &&
      player_frame_.Draw(renderer_.figures(), world, layout.player_frame.min)) {
    windows_.character.Toggle();
  }
  if (target_frame_.Draw(renderer_.figures(), target_, target_player_,
                         layout.target_frame.min) &&
      layout.touch) {
    LetGo();
  }
  float bar = 0.0f;
  if (now_.board) {
    bar = DrawBattleBoard(world.battle(), content_, layout.board);
  }
  if (const Figure* boss = ShownBoss(renderer_.figures(), target_)) {
    DrawBossBar(*boss, content_.monsters, layout.boss_bar,
                layout.touch ? 0.0f : bar);
  }
  if (const std::vector<uint32_t> fresh = hotbar_.Know(world); !fresh.empty()) {
    windows_.skills.Open(fresh);
  }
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
  if (!layout.touch &&
      player_frame_.DrawBeside(renderer_.figures(), world, hotbar_.box())) {
    windows_.character.Toggle();
  }
  LandMap& land_map = windows_.land_map;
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
      place && terrain.Walkable(place->x, place->z)) {
    WalkTo(connection, terrain, place->x, place->z);
  }
  // /loc, or a click on where you stand under the map, puts it in the line.
  const bool share = land_map.TakeShare();
  if (windows_.chat.TakeMarkAsked() || share) {
    if (const auto you =
            std::ranges::find_if(renderer_.figures(), &Figure::you);
        you != renderer_.figures().end()) {
      protocol::Mark here;
      here.set_land(static_cast<uint32_t>(land_));
      here.set_x(you->position.x);
      here.set_z(you->position.z);
      windows_.chat.Mark(here);
    }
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
