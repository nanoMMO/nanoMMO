#include "common/content/world.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/app/app.h"
#include "client/net/viewer.h"
#include "client/platform/device.h"
#include "client/platform/input.h"
#include "client/render/picking.h"
#include "client/scenery/castle/castle.h"
#include "client/scenery/terminals.h"
#include "client/ui/chat_window.h"
#include "client/ui/map.h"
#include "client/ui/quest_window.h"
#include "common/protocol/positions.h"
#include "common/terrain/lands.h"
#include "server/world/inventory.h"

namespace nanommo {
namespace {

// Seconds. Matches the server tick of 20 Hz.
constexpr float kInputTick = 0.05f;

Pace PaceWith(const protocol::Player& player, const ItemTable& items) {
  for (const uint32_t id : player.wearing()) {
    const auto item = items.by_id.find(id);
    if (item != items.by_id.end() && item->second.has_mount()) {
      return PaceOf(item->second.mount());
    }
  }
  return {};
}

// Meters. Arrival distance of click-to-move.
constexpr float kThere = 0.6f;

// Meters. How far away a drop shows its name under the pointer.
constexpr float kPointed = 30.0f;

// Heights of the figure of --view that the camera is away from it.
constexpr float kFramed = 3.5f;

// Seconds. The player counts as stopped if idle after this.
constexpr float kSetOff = 0.5f;

uint32_t Opponent(const protocol::Duel& duel) {
  return duel.state() == protocol::DUEL_FIGHTING ? duel.opponent_id() : 0;
}

}  // namespace

void App::Restart() {
  sent_.Clear();
  LetGo();
  nearby_ = 0;
  arrived_ = false;
  announcements_.Clear();
  lying_drops_ = LyingDrops();
  fetching_ = 0;
}

void App::LetGo() {
  target_ = 0;
  target_player_ = 0;
  attack_due_ = click_attacks_ = false;
}

void App::SendKeys(Link& connection) {
  const Vector3 direction =
      threshold_.taken() ? Vector3{} : camera_.Relative(input_.Movement());
  const bool run = input_.Running();
  click_attacks_ = click_attacks_ && ClickHeld();
  const bool attack = Attacking() && (target_ != 0 || target_player_ != 0);
  const float rise =
      swims_ || prediction_.pace().wings.ahead > 0.0f ? input_.Rising() : 0.0f;
  // A key held on the way out of the water doesn't jump on the bank.
  const bool jump = input_.Jumping();
  if (jump && !jump_held_ && !swims_) {
    ++keys_.jumps;
  }
  jump_held_ = jump;
  PressDash(direction);
  const bool steered = connection.world().steered();
  keys_.x = steered ? 0.0f : direction.x;
  keys_.z = steered ? 0.0f : direction.z;
  keys_.run = run;
  keys_.rise = rise;
  keys_.jump = jump;
  keys_.may_jump = !steered && !sits_;
  sent_.set_x(direction.x);
  sent_.set_z(direction.z);
  sent_.set_run(run);
  sent_.set_attack(attack);
  sent_.set_rise(rise);
  sent_.set_jumps(keys_.jumps);
  sent_.set_jump(jump);
  sent_.set_dashes(keys_.dashes);
  sent_.set_dash_yaw(connection.world().dash().presses() == keys_.dashes
                         ? 0.0f
                         : keys_.dash_yaw);
  sent_.set_target(target_);
  sent_.set_target_player(target_player_);
  sent_.set_talks_to(windows_.TalksTo());
  // At most kMostBehind inputs in one frame, see server/world/inputs.h.
  input_clock_ = std::min(input_clock_ + window_.step(), kInputTick * 3);
  while (input_clock_ >= kInputTick) {
    input_clock_ -= kInputTick;
    protocol::Input numbered = sent_;
    numbered.set_sequence(++sequence_);
    connection.TellSeen(numbered);
    numbered.set_drawn(interpolation_.Drawn(window_.now()));
    connection.Send(numbered);
    round_trip_.Sent(sequence_, GetTime());
    attack_due_ = false;
    if (arrived_ && terrain_) {
      prediction_.Walk(*terrain_, sequence_, keys_, kInputTick);
    }
  }
  round_trip_.Acked(connection.world().acked(), GetTime());
  if (direction.x != 0.0f || direction.z != 0.0f || attack) {
    destination_.reset();
    fetching_ = 0;
  }
}

void App::PressDash(Vector3 direction) {
  const std::optional<int> tapped =
      double_tap_.Update(input_.MovementKeys(), window_.step());
  const bool held = input_.Dashing();
  const bool pressed = held && !dash_held_;
  dash_held_ = held;
  if ((!pressed && !tapped) || swims_ || threshold_.taken()) {
    return;
  }
  if (tapped) {
    direction = camera_.Relative(MovementOf(*tapped));
  }
  ++keys_.dashes;
  if (direction.x != 0.0f || direction.z != 0.0f) {
    keys_.dash_yaw = std::atan2(direction.x, direction.z);
  } else if (const auto you =
                 std::ranges::find_if(renderer_.figures(), &Figure::you);
             you != renderer_.figures().end()) {
    keys_.dash_yaw = you->yaw;
  }
  if (prediction_.dash().cooldown <= 0.0f) {
    destination_.reset();
    fetching_ = 0;
  }
}

void App::Arrive(Link& connection) {
  const protocol::World& world = connection.world();
  if (world.players_size() != nearby_) {
    nearby_ = world.players_size();
    std::cout << "nanommo client: we're player " << world.you() << ", "
              << nearby_ << " nearby" << '\n';
  }
  // The land isn't known until the own player arrives.
  const bool arrived = world.you() != 0;
  const bool new_land =
      arrived && (!arrived_ || !terrain_ || terrain_->seed() != world.seed());
  // Building the terrain blocks, so the loading screen has to be opaque.
  if (new_land && loading_.covered()) {
    // Unknown lands from a newer server fall back to the first one.
    const Terrain& terrain = Settle(
        world.seed(),
        world.land() < Lands().size() ? static_cast<int>(world.land()) : 0);
    arrived_ = true;
    renderer_.set_gates();
    windows_.land_map.Build(terrain, land_, content_.world.lands(land_));
    std::cout << "nanommo client: in the " << Lands()[land_].name << '\n';
    arrival_due_ = true;
    turn_due_ = true;
    LetGo();
    destination_.reset();
    if (!glass_.idle()) {
      glass_ = {};
      renderer_.wires().Reset();
    }
    lying_drops_ = LyingDrops();
    fetching_ = 0;
    loading_.Lift();
  } else if (!arrived || new_land || session_.moving()) {
    loading_.Cover();
  } else if (loading_.covering()) {
    loading_.Lift();
  }
  now_.in_world =
      arrived && arrived_ && terrain_ && terrain_->seed() == world.seed();
}

const Terrain& App::Settle(uint32_t seed, int land) {
  if (terrain_ && terrain_->seed() == seed && land_ == land) {
    renderer_.Empty();
    return *terrain_;
  }
  land_ = land;
  const Terrain& terrain =
      terrain_.emplace(seed, ShapeOf(content_.world, land_));
  renderer_.set_terrain(terrain, land_);
  return terrain;
}

void App::PrepareLobby(const protocol::World& world, const Terrain& terrain) {
  const bool lobbied = Lands()[land_].battle && world.battle().lobby() > 0;
  if (lobbied == lobby_.has_value() && lobbied == renderer_.has_hall()) {
    return;
  }
  if (lobbied) {
    lobby_.emplace(content_.campus, terrain);
    const auto you =
        std::ranges::find(world.players(), world.you(), &protocol::Player::id);
    const auto faction = you != world.players().end()
                             ? content_.factions.find(you->faction())
                             : content_.factions.end();
    renderer_.set_hall(std::make_unique<Castle>(
                           lobby_->Model(faction != content_.factions.end()
                                             ? faction->second
                                             : factions::Faction()),
                           content_.campus.lobby_look(), lobby_->floor()),
                       lobby_->Bulks());
  } else {
    lobby_.reset();
    renderer_.set_hall(nullptr);
  }
  prediction_.set_built(lobby_ ? lobby_->built() : Built{});
}

void App::Correct(const protocol::World& world, const Terrain& terrain) {
  if (world.sent() == corrected_at_) {
    return;
  }
  corrected_at_ = world.sent();
  for (const protocol::Player& player : world.players()) {
    if (player.id() == world.you()) {
      prediction_.set_pace(PaceWith(player, content_.items));
      sits_ = Sits(content_.emotes, player.emote());
      const auto [at, air] = OwnIn(world, player);
      prediction_.Correct(terrain, at, world.acked(), kInputTick, air);
      // The server turns players to the center of a crossing as they arrive.
      if (std::exchange(turn_due_, false) &&
          terrain.AtCrossing(at.x.metres(), at.z.metres())) {
        camera_.Face(player.yaw());
      }
    }
  }
}

void App::PlaceFigures(std::vector<Figure>& figures, const Terrain& terrain) {
  for (Figure& figure : figures) {
    if (figure.you && prediction_.placed()) {
      figure.position.x = prediction_.shown_x();
      figure.position.z = prediction_.shown_z();
    }
  }
  for (Figure& figure : figures) {
    const float up = std::max(figure.elevation, 0.0f);
    figure.position.y =
        lobby_ && lobby_->Inside(figure.position.x, figure.position.z)
            ? lobby_->floor() + up
        : figure.swim != Swim::kNone ? Terrain::kSeaLevel - figure.depth
        : up > 0.0f                  ? terrain.Rest({.x = figure.position.x,
                                                     .z = figure.position.z,
                                                     .storey = figure.storey}) +
                          up
                    : footing_.HeightOf(Who(figure), figure.position.x,
                                        figure.position.z, figure.storey,
                                        terrain, step_);
  }
  footing_.Tidy();
}

void App::Fit(const Figure& shown) {
  if (std::exchange(framed_, Who(shown)) != Who(shown)) {
    framing_ = 1.0f - kFramed * shown.height / camera_.wanted();
  }
}

void App::FollowWithCamera(const Figure& you, const Terrain& terrain) {
  camera_.set_dive(you.swim == Swim::kUnder && !you.lava ? -you.elevation
                                                         : 0.0f);
  // The view goes along with wings.
  camera_.set_aloft(you.leap.aloft
                        ? std::optional(you.elevation * (1.0f - you.leap.wings))
                        : std::nullopt);
  camera_.Update(you.position, input_.CameraTurn(window_.step()),
                 input_.CameraTilt(),
                 input_.CameraZoom() + std::exchange(framing_, 0.0f), terrain,
                 renderer_.bulks(), window_.step(), renderer_.inside());
  Camera3D seen = camera_.camera();
  const float lift = renderer_.LiftAt(you.position);
  seen.position.y += lift;
  seen.target.y += lift;
  renderer_.set_camera(seen, true);
}

void App::KeepWalking(Link& connection, const Figure* you) {
  if (destination_) {
    walking_for_ += window_.step();
    const bool there = std::hypot(now_.here.x - destination_->x,
                                  now_.here.z - destination_->z) < kThere;
    const bool stopped = walking_for_ > kSetOff && you != nullptr &&
                         you->to == protocol::MOTION_IDLE;
    if (there || stopped || now_.dead) {
      destination_.reset();
    }
  }
  if (const std::optional<uint32_t> to =
          threshold_.Update(window_.step(), land_,
                            {.x = now_.here.x, .z = now_.here.z}, now_.dead)) {
    protocol::Input through = sent_;
    through.set_through(*to);
    connection.Send(through);
  }
  if (!destination_) {
    threshold_.Cancel();
  }
  renderer_.set_swallowed(threshold_.taken());
}

void App::ShowBlows(Link& connection, const Figure* you) {
  const uint32_t own = you != nullptr ? you->id : connection.world().you();
  for (const protocol::Event& event : connection.TakeEvents()) {
    combat_text_.Add(event, own);
    if (event.kind() == protocol::EVENT_HURT && event.player() == own &&
        you != nullptr && you->max_health > 0) {
      const float share = static_cast<float>(event.amount()) /
                          static_cast<float>(you->max_health);
      constexpr float kHeavy = 0.25f;
      if (share >= kHeavy) {
        renderer_.Jolt(std::min(0.4f + 1.2f * (share - kHeavy), 1.0f));
      }
    }
    if (event.kind() == protocol::EVENT_HIT) {
      renderer_.Struck(event.monster(), event.player());
    }
  }
  combat_text_.Update(step_);
}

void App::DropTargets(Link& connection, std::span<const Figure> figures) {
  if (std::ranges::none_of(figures, [this](const Figure& f) {
        return f.monster && f.id == target_ && f.to != protocol::MOTION_DEAD;
      })) {
    target_ = 0;
  }
  const std::string& enemy = connection.guild().war().enemy();
  if (target_player_ != Opponent(connection.duel()) &&
      std::ranges::none_of(figures, [&](const Figure& f) {
        return f.id == target_player_ && Enemy(f, enemy, now_.rival_of) &&
               f.to != protocol::MOTION_DEAD;
      })) {
    target_player_ = 0;
  }
}

void App::ShowBlights(const protocol::World& world) {
  std::vector<Blighted> blighted;
  for (const protocol::Blight& patch : world.blights()) {
    blighted.push_back(
        {.id = patch.id(),
         .x = Metres(patch.x_cm()),
         .z = Metres(patch.z_cm()),
         .radius = Metres(static_cast<int32_t>(patch.radius_cm())),
         .grown = 0.01f * static_cast<float>(patch.grown()),
         .fog = patch.fog()});
  }
  renderer_.set_blighted(std::move(blighted));
}

void App::UpdateDrops(Link& connection, const Terrain& terrain) {
  lying_drops_.Update(connection.drops(), connection.TakeTaken(),
                      renderer_.figures(), terrain, connection.world().you(),
                      SeenDrops::Clock::now(), window_.step());
  renderer_.set_drops(lying_drops_.shown());
  if (const std::vector<bool> gathered = lying_drops_.TakeGathered();
      !gathered.empty()) {
    sounds_.PickUp(std::ranges::find(gathered, true) != gathered.end());
  }
}

void App::UpdateWorld(Link& connection, const Terrain& terrain) {
  const protocol::World& world = connection.world();
  PrepareLobby(world, terrain);
  interpolation_.Add(world, GetTime());
  Correct(world, terrain);
  prediction_.Settle(window_.step());
  // Extrapolate within the tick, or the camera would move in 20 Hz steps.
  prediction_.Lead(terrain, keys_, input_clock_);
  protocol::World drawn =
      Predicted(interpolation_.Shown(world, window_.now(), &terrain),
                prediction_, keys_.x, keys_.z, keys_.run);
  const auto* viewer = dynamic_cast<const Viewer*>(&connection);
  if (viewer != nullptr && viewer->character() != nullptr) {
    // The figure is the player's, but moves without a prediction, which knows
    // no slow scenes.
    drawn.set_you(Rehearsal::kId);
  }
  std::vector<Figure> figures = animator_.Update(drawn, step_, &terrain);
  PlaceFigures(figures, terrain);
  windows_.land_map.Follow(terrain, figures);
  const auto found = std::ranges::find_if(figures, &Figure::you);
  const Figure* you = found != figures.end() ? &*found : nullptr;
  now_.dead =
      viewer == nullptr && you != nullptr && you->to == protocol::MOTION_DEAD;
  swims_ = you != nullptr && !now_.dead && you->swim != Swim::kNone;
  now_.here = Vector3{0.0f, 0.0f, 0.0f};
  std::optional<int> storey;
  if (you != nullptr) {
    if (Lands()[land_].battle) {
      now_.rival_of = you->faction;
    }
    if (viewer != nullptr) {
      Fit(*you);
    }
    FollowWithCamera(*you, terrain);
    now_.here = you->position;
    if (!now_.dead) {
      storey = you->storey;
    }
  } else if (viewer != nullptr && !figures.empty()) {
    Figure& shown = figures.front();
    shown.variant = viewer->variant();
    Fit(shown);
    FollowWithCamera(shown, terrain);
    now_.here = shown.position;
  }
  KeepWalking(connection, you);
  ShowBlows(connection, you);
  bubbles_.Hear(connection.chat(), [this](const protocol::Chat& line) {
    std::string text =
        line.has_item() ? LinkedText(line.text(), line.item(), content_.items)
                        : line.text();
    return line.has_mark() ? MarkedText(text, line.mark()) : text;
  });
  bubbles_.Update(window_.step());
  MarkQuestGivers(figures, content_, connection.quests());
  DropTargets(connection, figures);
  renderer_.set_arrivals(true);
  renderer_.set_figures(std::move(figures));
  ShowBlights(world);
  if (!lobby_ && Lands()[land_].battle) {
    now_.standards =
        Banners(content_.campus, world.battle(), content_.factions);
  }
  UpdateDrops(connection, terrain);
  if (storey) {
    now_.reached = lying_drops_.Near(now_.here, *storey);
  }
  renderer_.set_sky(world.sky(), {});
  renderer_.set_wall_clock(
      std::chrono::duration<double>(
          std::chrono::system_clock::now().time_since_epoch())
          .count());
  renderer_.Animate(step_);
  sounds_.Hear(renderer_, terrain, land_, now_.here, camera_.camera(),
               renderer_.shown_sky());
  if (!glass_.idle()) {
    const world::Terminal& own =
        content_.world.lands(land_).terminals(glass_.terminal());
    sounds_.Hum(glass_.lit(),
                std::hypot(own.x() - now_.here.x, own.z() - now_.here.z));
  }
}

void App::Click(Link& connection, const Terrain& terrain) {
  const std::optional<Vector2> pointer = input_.PointerPosition();
  if (!pointer || now_.dead) {
    return;
  }
  const protocol::World& world = connection.world();
  const bool rod = RodReach(content_.items, connection.inventory()) > 0.0f;
  // The game's terrain and drops are at rest, and the figures are as drawn.
  const Ray ray = GetScreenToWorldRay(*pointer, camera_.camera());
  const Ray drawn = GetScreenToWorldRay(*pointer, renderer_.camera());
  const Figure* npc = PickNpc(renderer_.figures(), drawn, now_.here);
  const Figure* monster =
      npc == nullptr
          ? PickMonster(renderer_.figures(), drawn, Opponent(connection.duel()),
                        connection.guild().war().enemy(), now_.rival_of)
          : nullptr;
  if (npc == nullptr && monster == nullptr) {
    now_.pointed_drop = lying_drops_.Pick(ray, now_.here, kPointed);
  }
  const Knot* knot = npc == nullptr && monster == nullptr && !now_.pointed_drop
                         ? PickKnot(renderer_.knots(), ray, now_.here)
                         : nullptr;
  if (npc != nullptr) {
    now_.pointing = Pointing::kNpc;
  } else if (knot != nullptr) {
    now_.pointing = Pointing::kGate;
  } else if (monster != nullptr) {
    now_.pointing = Pointing::kMonster;
  } else if (now_.pointed_drop) {
    now_.pointing = Pointing::kItem;
  } else if (const std::optional<int> glass = PickTerminal(
                 terrain, content_.world.lands(land_), ray, now_.here)) {
    now_.pointing = Pointing::kTerminal;
    now_.terminal = *glass;
  }
  if (const Figure* anyone = PickAnyone(renderer_.figures(), drawn)) {
    now_.pointed = Who(*anyone);
  }
  if (input_.ClickedWorld()) {
    const std::optional<Vector3> water = npc == nullptr && monster == nullptr &&
                                                 !now_.pointed_drop &&
                                                 knot == nullptr && rod
                                             ? PickWater(terrain, ray)
                                             : std::nullopt;
    const bool fishing = std::ranges::any_of(
        world.players(), [&world](const protocol::Player& p) {
          return p.id() == world.you() && p.has_fishing();
        });
    if (now_.pointed_drop) {
      const Vector3& rest = now_.pointed_drop->rest;
      fetching_ = now_.pointed_drop->id;
      if (std::hypot(rest.x - now_.here.x, rest.z - now_.here.z) >
          kPromptReach) {
        WalkTo(connection, terrain, terrain.Under(rest.x, rest.y, rest.z));
      }
    } else if (knot != nullptr) {
      if (const Gate* gate = GateBetween(land_, knot->to)) {
        GoThrough(connection, terrain, *gate);
      }
    } else if (now_.pointing == Pointing::kTerminal) {
      Touch(now_.terminal);
    } else if (water) {
      protocol::Input fish = sent_;
      if (fishing) {
        fish.mutable_fish()->set_reel(true);
      } else {
        *fish.mutable_fish()->mutable_cast() =
            ToProtocol({.x = water->x, .z = water->z});
      }
      connection.Send(fish);
    } else if (npc == nullptr) {
      // A tap on the ground keeps the target on a touch screen.
      if (monster != nullptr || !TouchScreen()) {
        const bool player = monster != nullptr && !monster->monster;
        target_ = monster != nullptr && !player ? monster->id : 0;
        target_player_ = player ? monster->id : 0;
        // One swing for a click, and more while the button is down.
        attack_due_ = click_attacks_ = monster != nullptr && InReach(*monster);
      }
    } else {
      windows_.Open(*npc, connection.quests());
    }
  }
  if (npc == nullptr && monster == nullptr && !now_.pointed_drop &&
      knot == nullptr && now_.pointing != Pointing::kTerminal &&
      input_.WalkHere()) {
    if (const std::optional<Vector3> ground = PickGround(terrain, ray)) {
      const Position to = terrain.Under(ground->x, ground->y, ground->z);
      const Vector3 wet = PickWater(terrain, ray).value_or(*ground);
      if (terrain.Walkable(to)) {
        WalkTo(connection, terrain, to);
      } else if (!rod && !terrain.shape().liquid.lava() &&
                 terrain.Swimmable(wet.x, wet.z)) {
        // With a rod, the click has cast the line.
        WalkTo(connection, terrain, {.x = wet.x, .z = wet.z});
      }
    }
  }
}

bool App::Attacking() const {
  // In deep water and on wings, the attack disc goes down.
  return !threshold_.taken() && !swims_ && !prediction_.flies() &&
         (attack_due_ || click_attacks_ || hotbar_.HoldsAttack(input_) ||
          input_.AttackDiscHeld());
}

bool App::InReach(const Figure& target) const {
  const auto you = std::ranges::find_if(renderer_.figures(), &Figure::you);
  if (you == renderer_.figures().end()) {
    return false;
  }
  const auto weapon = content_.items.by_id.find(you->weapon);
  const auto attack = content_.skills.by_id.find(content_.skills.attack);
  const float reach =
      weapon != content_.items.by_id.end() && weapon->second.has_weapon()
          ? weapon->second.weapon().reach()
      : attack != content_.skills.by_id.end() ? attack->second.effect().reach()
                                              : 0.0f;
  return you->storey == target.storey &&
         std::hypot(target.position.x - you->position.x,
                    target.position.z - you->position.z) <= reach;
}

void App::Touch(int terminal) {
  const world::Terminal& own = content_.world.lands(land_).terminals(terminal);
  glass_.Touch(terminal, {own.x(), own.z()});
}

void App::PickUp(bool all) {
  if (now_.dead) {
    fetching_ = 0;
    return;
  }
  if (all && !now_.reached.empty()) {
    now_.pick_up.emplace().set_pick_up_all(true);
    return;
  }
  if (fetching_ == 0) {
    return;
  }
  const std::vector<LyingDrop>& drops = renderer_.drops();
  const auto drop = std::ranges::find(drops, fetching_, &LyingDrop::id);
  if (drop == drops.end() || !drop->lies) {
    fetching_ = 0;
    return;
  }
  if (std::hypot(drop->rest.x - now_.here.x, drop->rest.z - now_.here.z) <=
      kPromptReach) {
    now_.pick_up.emplace().set_pick_up(fetching_);
    fetching_ = 0;
  } else if (!destination_ ||
             std::hypot(destination_->x - drop->rest.x,
                        destination_->z - drop->rest.z) > kThere) {
    // Stopped, or sent elsewhere.
    fetching_ = 0;
  }
}

void App::WalkTo(Link& connection, const Terrain& terrain, Position to) {
  protocol::Input walk = sent_;
  *walk.mutable_walk_to() = ToProtocol(to);
  connection.Send(walk);
  const float height = terrain.Height(to);
  destination_ =
      Vector3{to.x.metres(),
              to.storey == 0 ? std::max(height, Terrain::kSeaLevel) : height,
              to.z.metres()};
  walking_for_ = 0.0f;
  threshold_.Cancel();
}

void App::GoThrough(Link& connection, const Terrain& terrain,
                    const Gate& gate) {
  const bool walking = destination_.has_value();
  threshold_.Ask(gate);
  // A walk to another place would leave the gate's reach.
  if (walking || !threshold_.taken()) {
    WalkTo(connection, terrain, PositionOf(gate.place));
    threshold_.Ask(gate);
  }
}

void App::Show(Link& connection, const Terrain& terrain) {
  renderer_.set_target(target_, target_player_);
  renderer_.set_destination(destination_);
  std::optional<Vector3> flag;
  if (const protocol::Duel& duel = connection.duel(); duel.has_flag()) {
    const Position at = FromProtocol(duel.flag());
    flag = Vector3{at.x.metres(), terrain.Height(at), at.z.metres()};
  }
  renderer_.set_flag(flag);
  telegraphs_.Update(connection.world(), step_, now_.rival_of);
  renderer_.set_telegraphs(telegraphs_.shown());
}

}  // namespace nanommo
