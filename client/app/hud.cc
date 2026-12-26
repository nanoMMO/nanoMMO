#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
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
#include "client/render/picking.h"
#include "client/scenery/terminals.h"
#include "client/ui/announcements.h"
#include "client/ui/battle_board.h"
#include "client/ui/boss_bar.h"
#include "client/ui/compass.h"
#include "client/ui/drop_names.h"
#include "client/ui/key_prompt.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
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
  const std::string place = in_town ? town
                            : at_crossing
                                ? CrossingName(own_land_.crossing().name())
                                : "";
  if (arrival_due_ && !loading_.covering() &&
      you != renderer_.figures().end()) {
    arrival_due_ = false;
    town_gate_.Arrive(in_town);
    crossing_gate_.Arrive(at_crossing);
    announcements_.Announce(
        place.empty() ? land_name : place,
        place.empty()
            ? session_.world_name()
            : absl::Substitute("$0, $1", land_name, session_.world_name()),
        Tone::kPlace);
  } else if (!arrival_due_) {
    const bool entered = town_gate_.Entered(in_town, now);
    if (crossing_gate_.Entered(at_crossing, now) || entered) {
      announcements_.Announce(place, land_name, Tone::kPlace);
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
      }
    }
    if (news.level > 0) {
      announcements_.Announce(absl::Substitute(Tr("Level $0"), news.level),
                              you->name, Tone::kReached);
    }
  }
  announcements_.Update(now);
  announcements_.Draw(corner);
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
  if (const std::optional<Place> place = land_map.TakeWalk()) {
    Position at = PositionOf(*place);
    const auto you = std::ranges::find_if(renderer_.figures(), &Figure::you);
    if (land_map.indoors() && you != renderer_.figures().end()) {
      at.storey = you->storey;
    }
    const Gate* gate =
        at.storey == 0 ? GateInReach(land_, place->x, place->z) : nullptr;
    if (gate != nullptr) {
      GoThrough(connection, terrain, *gate);
    } else if (const std::optional<Position> to = terrain.Standing(at)) {
      WalkTo(connection, terrain, *to);
    }
  }
  // The menu would cover the chat input.
  if (land_map.TakeShare()) {
    windows_.game_menu.Close();
    ShareMark();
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
  const bool battle = Lands()[land_].battle;
  looks::DrawPlates(
      renderer_.figures(), renderer_.camera(), telegraphs_.shown(),
      connection.guild().war().enemy(), now_.rival_of,
      {.settings = settings_.ui.nameplates,
       .pointed = now_.pointed,
       .target = target_,
       .target_player = target_player_,
       .land = &terrain,
       .party = &connection.party(),
       .taken = looks::TakenBy(layout, connection.party().members_size() > 0),
       .emblems = battle ? &content_.factions : nullptr});
  crystal_.Follow(renderer_.figures(), target_, target_player_, window_.step());
  crystal_.Draw(ImGui::GetBackgroundDrawList(), renderer_.camera(),
                battle && target_player_ != 0 ? Ui(looks::kPennant) : 0.0f);
  if (settings_.ui.bubbles) {
    const bool target = target_ != 0 || target_player_ != 0;
    DrawBubbles(bubbles_, renderer_.figures(), renderer_.camera(),
                target ? layout.target_frame : Box());
  }
  DrawCombatText(combat_text_, renderer_.figures(), renderer_.camera());
  DrawDropNames(
      renderer_.drops(), renderer_.drop_models(), renderer_.camera(), now_.here,
      now_.pointed_drop ? std::optional(now_.pointed_drop->id) : std::nullopt,
      content_.items);
}

void App::OfferKey(Link& connection, const Terrain& terrain) {
  const Layout& layout = now_.layout;
  const Vector2 over =
      layout.touch
          ? Vector2{(layout.player_frame.min.x + layout.player_frame.max.x) /
                        2.0f,
                    layout.player_frame.min.y - Ui(12.0f)}
          : Vector2{layout.hotbar.x, HealthTop(hotbar_.box()) - Ui(10.0f)};
  const std::optional<int> to = threshold_.Offered();
  const std::optional<int> near = !to && !now_.dead && glass_.idle()
                                      ? TerminalNear(own_land_, now_.here)
                                      : std::nullopt;
  const bool pressed = !input_.Typing() && IsKeyPressed(KEY_F);
  // Drops are the last to take the key.
  PickUp(pressed && !to && !near);
  if (to) {
    const bool clicked = DrawPrompt(Lands()[*to], over, layout.touch);
    const Gate* gate = GateBetween(land_, *to);
    if (gate != nullptr && (clicked || pressed)) {
      GoThrough(connection, terrain, *gate);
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
  }
  if (now_.pointing == Pointing::kTerminal) {
    CentredTooltip(Tr("Standing glass"), {});
  }
}

void App::DrawPinnedCompass() {
  const Layout& layout = now_.layout;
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
}

void App::DrawFrames(Link& connection) {
  const Layout& layout = now_.layout;
  const protocol::World& world = connection.world();
  if (layout.touch &&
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
  if (now_.board) {
    DrawBattleBoard(world.battle(), content_, layout.board);
  } else if (connection.guild().war().left() > 0 && !layout.touch) {
    DrawWarBoard(connection.guild(),
                 windows_.guild.WarLeft(connection.guild().war()),
                 layout.board);
  }
}

void App::BuildHotbar(Link& connection) {
  const Layout& layout = now_.layout;
  const protocol::World& world = connection.world();
  std::optional<uint32_t> skill;
  if (!layout.touch) {
    skill = hotbar_.Build(input_, renderer_.figures(), world, target_,
                          target_player_, layout.hotbar);
  } else if (!swims_ && !prediction_.flies()) {
    skill = hotbar_.BuildArcs(input_.fingers(), renderer_.figures(), world,
                              target_, target_player_, layout.controls);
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
                         false)) {
      windows_.game_menu.Open(MenuTab::kQuests);
    }
  } else if (!windows_.chat.open() &&
             DrawQuestTracker(content_, connection.quests(), land_,
                              layout.quests, true)) {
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
    DrawUnderMenu(connection, terrain);
    return;
  }
  const float cooldown = terrain.shape().dash.cooldown;
  const float dash_cooling =
      cooldown > 0.0f ? prediction_.dash().cooldown / cooldown : 0.0f;
  if (layout.touch) {
    DrawTouchControls(dash_cooling);
  }
  DrawOverWorld(connection, terrain);
  OfferKey(connection, terrain);
  if (death_screen_.Build(now_.dead, world.respawn())) {
    protocol::Input respawn = sent_;
    respawn.set_respawn(true);
    connection.Send(respawn);
  }
  DrawPinnedCompass();
  Announce(connection.quests(),
           {layout.announcements.x, layout.announcements.y});
  DrawFrames(connection);
  Learn(world);
  BuildHotbar(connection);
  if (!layout.touch &&
      DrawPlayerOverHotbar(renderer_.figures(), world, hotbar_.box(),
                           1.0f - dash_cooling)) {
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
  const Vector3 at{pin_->x(), 0.0f, pin_->z()};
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
