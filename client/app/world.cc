#include "common/content/world.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/app/app.h"
#include "client/i18n/messages.h"
#include "client/net/viewer.h"
#include "client/platform/device.h"
#include "client/platform/input.h"
#include "client/render/parting.h"
#include "client/render/picking.h"
#include "client/render/talk_view.h"
#include "client/scenery/castle/castle.h"
#include "client/scenery/terminals.h"
#include "client/ui/chat_window.h"
#include "client/ui/looks/sight.h"
#include "client/ui/map.h"
#include "client/ui/quest_window.h"
#include "common/content/continent.h"
#include "common/content/npcs.h"
#include "common/protocol/positions.h"
#include "common/terrain/ground.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "server/world/barriers.h"
#include "server/world/bodies.h"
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

// Meters. How far others may push a player who arrives through a gate.
constexpr float kRoundTheGate = 1.0f;

// Meters. How far away a drop shows its name under the pointer.
constexpr float kPointed = 30.0f;

// Heights of the figure of --view that the camera is away from it.
constexpr float kFramed = 3.5f;

// Seconds. The player counts as stopped if idle after this.
constexpr float kSetOff = 0.5f;

}  // namespace

void App::Restart() {
  sent_.Clear();
  LetGo();
  nearby_ = 0;
  arrived_ = false;
  announcements_.Clear();
  lying_drops_ = LyingDrops();
  slow_time_ = SlowTime();
  EndWalk();
  harvests_shown_.reset();
  cinema_.Stop();
  watched_.clear();
  sheltered_ = false;
}

void App::LetGo() {
  target_ = 0;
  target_player_ = 0;
  attack_due_ = click_attacks_ = false;
}

void App::SendKeys(Link& connection) {
  const Vector3 movement = threshold_.taken() ? Vector3{} : input_.Movement();
  const Vector3 direction = camera_.Relative(movement);
  const bool run = input_.Running();
  click_attacks_ = click_attacks_ && ClickHeld();
  const bool attack = Attacking() && (target_ != 0 || target_player_ != 0);
  const float rise =
      swims_ || prediction_.pace().wings.ahead > 0.0f ? input_.Rising() : 0.0f;
  // A key held on the way out of the water doesn't jump on the bank.
  const bool jump = input_.Jumping();
  if (jump && !jump_held_ && !swims_ && !cinema_.playing()) {
    ++keys_.jumps;
  }
  jump_held_ = jump;
  PressDash(direction);
  const bool steered = connection.world().steered();
  keys_.x = steered ? 0.0f : direction.x;
  keys_.z = steered ? 0.0f : direction.z;
  keys_.run = run;
  keys_.back = WalksBack(movement, run, keys_.back);
  keys_.rise = rise;
  keys_.jump = jump;
  keys_.may_jump = !steered && !sits_;
  keys_.may_dash = !sits_ && (!steered || led_);
  sent_.set_x(direction.x);
  sent_.set_z(direction.z);
  sent_.set_run(run);
  sent_.set_back(keys_.back);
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
  // An animal waits for the hand, as an NPC does who talks.
  sent_.set_talks_to(petting_ != 0 ? petting_ : windows_.TalksTo());
  if (cinema_.playing()) {
    StandStill();
  }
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
    if (arrived_ && ground_) {
      prediction_.Walk(*ground_, sequence_, keys_, kInputTick);
    }
  }
  round_trip_.Acked(connection.world().acked(), GetTime());
  if (direction.x != 0.0f || direction.z != 0.0f || attack) {
    EndWalk();
  }
}

void App::StandStill() {
  keys_.x = keys_.z = keys_.rise = 0.0f;
  keys_.jump = keys_.may_jump = keys_.may_dash = false;
  sent_.set_x(0.0f);
  sent_.set_z(0.0f);
  sent_.set_rise(0.0f);
  sent_.set_jump(false);
  sent_.set_attack(false);
}

void App::PressDash(Vector3 direction) {
  const std::optional<int> tapped =
      double_tap_.Update(input_.MovementKeys(), window_.step());
  const bool held = input_.Dashing();
  const bool pressed = held && !dash_held_;
  dash_held_ = held;
  if ((!pressed && !tapped) || swims_ || threshold_.taken() ||
      cinema_.playing()) {
    return;
  }
  if (tapped) {
    direction = camera_.Relative(MovementOf(*tapped));
  }
  ++keys_.dashes;
  const bool turns = direction.x != 0.0f || direction.z != 0.0f;
  if (turns) {
    keys_.dash_yaw = std::atan2(direction.x, direction.z);
  } else if (const auto you =
                 std::ranges::find_if(renderer_.figures(), &Figure::you);
             you != renderer_.figures().end()) {
    keys_.dash_yaw = you->yaw;
  }
  // A walk to a place goes on through a dash without movement keys.
  if (turns && prediction_.dash().cooldown <= 0.0f) {
    EndWalk();
  }
}

void App::Arrive(Link& connection) {
  const protocol::World& world = connection.world();
  if (world.players_size() != nearby_) {
    nearby_ = world.players_size();
    std::cout << "nanommo client: we're player " << world.you() << ", "
              << nearby_ << " nearby" << '\n';
  }
  // The land isn't known until the client's player arrives.
  const bool arrived = world.you() != 0;
  const bool new_land =
      arrived && (!arrived_ || !terrain_ || terrain_->seed() != world.seed());
  // Over a seam on foot or by air. A gate hides its jump behind the screen.
  const bool walked =
      new_land && arrived_ && world.joined() && ground_ && ground_->joined() &&
      !threshold_.taken() && !loading_.covering() &&
      world.land() < Lands().size() &&
      renderer_.Draws(static_cast<int>(world.land())) &&
      ground_->Of(static_cast<int>(world.land())).seed() == world.seed();
  // Building the terrain blocks, so the loading screen has to be opaque.
  if (walked) {
    cinema_.Stop();
    Cross(static_cast<int>(world.land()));
  } else if (new_land && loading_.covered()) {
    cinema_.Stop();
    // Unknown lands from a newer server fall back to the first one.
    const int land =
        world.land() < Lands().size() ? static_cast<int>(world.land()) : 0;
    // Ahead of the land, whose uploads wait for the GPU process of a browser.
    renderer_.BuildLooks(land);
    const Terrain& terrain = Settle(world.seed(), land, world.joined());
    arrived_ = true;
    renderer_.set_gates();
    if (!windows_.land_map.Has(land_)) {
      windows_.land_map.Add(terrain, land_, own_land_);
    }
    windows_.land_map.Show(terrain, land_);
    std::cout << "nanommo client: in the " << Lands()[land_].name << '\n';
    arrival_due_ = true;
    turn_due_ = true;
    LetGo();
    EndWalk();
    if (!glass_.idle()) {
      glass_ = {};
      renderer_.wires().Reset();
    }
    lying_drops_ = LyingDrops();
    harvests_shown_.reset();
  } else if (!arrived || new_land || session_.moving()) {
    loading_.Cover();
  } else if (!coming_.empty()) {
    DrawNeighbor();
  } else if (loading_.covering()) {
    loading_.Lift();
  }
  now_.in_world =
      arrived && arrived_ && terrain_ && terrain_->seed() == world.seed();
  if (now_.in_world && !own_land_.stages().empty()) {
    OpenDoors(world.dungeon());
  }
}

void App::OpenDoors(const protocol::Dungeon& dungeon) {
  renderer_.set_dungeon(dungeon);
  const auto cleared = static_cast<int>(dungeon.cleared());
  if (tiles_.size() == 1 && cleared != opened_) {
    // In place, since ground_ and terrain_ refer to it.
    tiles_.front() = tiles_.front().Opened(cleared);
    opened_ = cleared;
  }
}

const Terrain& App::Settle(uint32_t seed, int land, bool joined) {
  const world::World& world = content_.world;
  joined = joined && TileOf(world, land).has_value();
  const bool same = joined == LandsAreJoined();
  if (terrain_ != nullptr && terrain_->seed() == seed && land_ == land &&
      same) {
    renderer_.Empty();
    return *terrain_;
  }
  renderer_.DrawAhead();
  JoinLands(joined);
  const uint32_t of_world = seed - Lands()[land].seed;
  const bool next_tile = joined && same && terrain_ != nullptr && ground_ &&
                         ground_->joined() &&
                         terrain_->seed() - Lands()[land_].seed == of_world;
  land_ = land;
  if (!next_tile) {
    ground_.reset();
    coming_.clear();
    tiles_.clear();
    opened_ = 0;
    windows_.land_map.Clear();
    if (joined) {
      tiles_ = JoinedTerrainsOf(world, of_world);
    } else {
      tiles_.emplace_back(seed, ShapeOf(world, land_));
    }
    ground_ =
        std::make_unique<const WorldGround>(std::span<const Terrain>(tiles_));
  }
  terrain_ = &ground_->Of(land_);
  own_land_ = LandAt(joined ? JoinedLandOf(world, land_) : world.lands(land_),
                     terrain_->middle());
  seats_ = SeatsOf(own_land_);
  if (!next_tile || !renderer_.Draws(land_)) {
    DrawLands();
  } else {
    renderer_.Empty();
  }
  return *terrain_;
}

void App::DrawLands() {
  renderer_.set_terrain(*terrain_, land_);
  harvests_shown_.reset();
  coming_.clear();
  for (const Terrain& tile : tiles_) {
    if (&tile != terrain_) {
      coming_.push_back(&tile);
    }
  }
}

void App::DrawNeighbor() {
  const Terrain& tile = *coming_.back();
  coming_.pop_back();
  const int land = tile.shape().join.land;
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
  // Browsers and phones have the memory for one land.
  const bool aloft = std::ranges::any_of(tiles_, [](const Terrain& one) {
    return !one.shape().sky_islands.empty();
  });
  renderer_.BuildLooks(land);
  renderer_.Add(renderer_.Build(tile, land, aloft));
  harvests_shown_.reset();
#endif
  if (!windows_.land_map.Has(land)) {
    windows_.land_map.Add(
        tile, land, LandAt(JoinedLandOf(content_.world, land), tile.middle()));
  }
}

void App::Cross(int land) {
  land_ = land;
  terrain_ = &ground_->Of(land);
  own_land_ = LandAt(JoinedLandOf(content_.world, land), terrain_->middle());
  seats_ = SeatsOf(own_land_);
  windows_.land_map.Show(*terrain_, land_);
  arrival_due_ = true;
  std::cout << "nanommo client: in the " << Lands()[land_].name << '\n';
}

void App::PrepareLobby(const protocol::World& world, const Terrain& terrain) {
  const bool battle = Lands()[land_].battle;
  const bool lobbied = battle && world.battle().lobby() > 0;
  animator_.set_battle(battle);
  renderer_.set_battle(battle);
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
    renderer_.AddHall(
        lobby_->Model(faction != content_.factions.end() ? faction->second
                                                         : factions::Faction()),
        content_.campus.lobby_look(), lobby_->floor(), lobby_->Bulks());
  } else {
    lobby_.reset();
    renderer_.RemoveHall();
  }
}

void App::Correct(const protocol::World& world) {
  if (world.sent() == corrected_at_) {
    return;
  }
  corrected_at_ = world.sent();
  prediction_.set_built(lobby_ ? lobby_->built()
                               : BarriersIn(world, content_.monsters));
  std::vector<Body> others;
  Body own;
  for (const protocol::Player& player : world.players()) {
    const Body body{.id = player.id(),
                    .at = PositionOf(player),
                    .room = RoomOf(PaceWith(player, content_.items))};
    if (player.id() == world.you()) {
      own = body;
    } else if (player.motion() != protocol::MOTION_DEAD) {
      others.push_back(body);
    }
  }
  prediction_.set_others(std::move(others), own);
  for (const protocol::Player& player : world.players()) {
    if (player.id() == world.you()) {
      prediction_.set_pace(PaceWith(player, content_.items));
      sits_ = Sits(content_.emotes, player.emote());
      led_ = world.steered() && player.motion() == protocol::MOTION_RUN;
      const auto [at, air] = OwnIn(world, player);
      prediction_.set_held(world.seat() != 0);
      prediction_.Correct(*ground_, at, world.acked(), kInputTick, air);
      if (std::exchange(turn_due_, false)) {
        // The server turned the player too, unless the gate has no facing.
        const Gate* gate = GateInReach(land_, at.x.metres(), at.z.metres(),
                                       kArrival + kRoundTheGate);
        if (gate != nullptr && gate->facing) {
          camera_.Face(player.yaw());
        }
      }
    }
  }
}

void App::PlaceFigures(std::vector<Figure>& figures) {
  for (Figure& figure : figures) {
    if (figure.you && prediction_.placed()) {
      figure.position.x = prediction_.shown_x();
      figure.position.z = prediction_.shown_z();
    }
  }
  for (Figure& figure : figures) {
    const Terrain& terrain = ground_->At(figure.position.x, figure.position.z);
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

void App::FollowWithCamera(const Figure& you) {
  camera_.set_dive(you.swim == Swim::kUnder && !you.lava ? -you.elevation
                                                         : 0.0f);
  // The view goes along with wings.
  camera_.set_aloft(you.leap.aloft
                        ? std::optional(you.elevation * (1.0f - you.leap.wings))
                        : std::nullopt);
  camera_.Update(you.position, input_.CameraTurn(window_.step()),
                 input_.CameraTilt(window_.step()),
                 input_.CameraZoom() + std::exchange(framing_, 0.0f), *ground_,
                 renderer_.bulks(), window_.step(), renderer_.inside());
  Camera3D seen = camera_.camera();
  const float lift = renderer_.LiftAt(you.position);
  seen.position.y += lift;
  seen.target.y += lift;
  renderer_.set_camera(seen, true);
}

void App::ShowBoth(const Figure& npc) {
  const std::vector<Figure>& figures = renderer_.figures();
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end()) {
    return;
  }
  // A talk opens before the walk to the NPC ends, which changes the view.
  const bool walks_up =
      destination_ &&
      Vector3Distance(*destination_, npc.position) <= kTalkReach;
  const Vector3 stands = walks_up ? *destination_ : you->position;
  // Meters.
  constexpr float kAround = 20.0f;
  const std::vector<BoundingBox> furniture =
      renderer_.FurnitureNear(stands, kAround);
  const TalkPlace place = {.ground = *ground_,
                           .bulks = renderer_.bulks(),
                           .furniture = furniture,
                           .inside = renderer_.inside(),
                           .aspect = static_cast<float>(GetScreenWidth()) /
                                     static_cast<float>(GetScreenHeight())};
  talk_turn_ = TurnToShowBoth(camera_, stands, npc.position, place);
  if (!talk_turn_) {
    return;
  }
  if (LessMotion()) {
    camera_ = Turned(camera_, you->position, talk_turn_->radians, place);
  } else {
    camera_.TurnBy(talk_turn_->radians);
  }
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

void App::ShowBlow(const protocol::Event& event) {
  const bool missed = event.result() == protocol::HIT_MISSED;
  if (event.kind() == protocol::EVENT_HIT) {
    if (missed) {
      renderer_.Missed(event.player(), event.monster(), true);
    } else {
      renderer_.Struck(event.monster(), event.player());
    }
  } else if (event.kind() == protocol::EVENT_HURT) {
    if (!missed) {
      renderer_.Hurt(event.player(), event.amount());
    } else if (event.striker() != 0) {
      renderer_.Missed(event.striker(), event.player(), false);
    }
  }
}

void App::ShowBlows(Link& connection, const Figure* you) {
  const uint32_t own = you != nullptr ? you->id : connection.world().you();
  for (const protocol::Event& event :
       slow_time_.Due(connection.TakeEvents(), window_.now())) {
    combat_text_.Add(event, own);
    if (event.has_roll() && event.player() == own) {
      nerd_.Struck(event);
    }
    if (event.kind() == protocol::EVENT_DEATH && event.player() == own) {
      death_screen_.Tell(Translated(event.message(), content_));
    }
    if (event.kind() == protocol::EVENT_HURT && event.player() == own &&
        you != nullptr && you->max_health > 0) {
      const float share = static_cast<float>(event.amount()) /
                          static_cast<float>(you->max_health);
      constexpr float kHeavy = 0.25f;
      if (share >= kHeavy) {
        renderer_.Jolt(std::min(0.4f + 1.2f * (share - kHeavy), 1.0f));
      }
    }
    if (event.kind() == protocol::EVENT_LEVEL) {
      renderer_.LeveledUp(event.player());
    }
    ShowBlow(event);
  }
  combat_text_.Update(step_);
}

Hostility App::Enemies(const Link& connection) const {
  const protocol::Duel& duel = connection.duel();
  return {.opponent =
              duel.state() == protocol::DUEL_FIGHTING ? duel.opponent_id() : 0,
          .guild = connection.guild().war().enemy(),
          .rival_of = now_.rival_of};
}

void App::DropTargets(Link& connection, std::span<const Figure> figures) {
  if (std::ranges::none_of(figures, [this](const Figure& f) {
        return f.monster && f.id == target_ && f.to != protocol::MOTION_DEAD &&
               InSight(f, now_.here);
      })) {
    target_ = 0;
  }
  const Hostility enemies = Enemies(connection);
  if (target_player_ != enemies.opponent &&
      std::ranges::none_of(figures, [&](const Figure& f) {
        return f.id == target_player_ && Enemy(f, enemies) &&
               f.to != protocol::MOTION_DEAD && InSight(f, now_.here);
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
                      SeenDrops::Clock::now(), step_);
  renderer_.set_drops(lying_drops_.shown());
  if (!lying_drops_.TakeGathered().empty()) {
    sounds_.PickUp();
  }
}

void App::UpdateHarvests(Link& connection) {
  const SeenHarvests& harvests = connection.harvests();
  if (harvests_shown_ == harvests.revision()) {
    return;
  }
  renderer_.set_harvested(
      harvests.all(),
      !harvests_shown_ || harvests_started_ != harvests.starts());
  harvests_shown_ = harvests.revision();
  harvests_started_ = harvests.starts();
}

void App::UpdateWorld(Link& connection, const Terrain& terrain) {
  const protocol::World& newest = connection.world();
  PrepareLobby(newest, terrain);
  slow_time_.Follow(newest, window_.now());
  const protocol::World& world = slow_time_.Shown(newest);
  interpolation_.Add(world, GetTime() - slow_time_.behind());
  Correct(newest);
  prediction_.Settle(window_.step());
  // Extrapolate within the tick, or the camera would move in 20 Hz steps.
  prediction_.Lead(*ground_, keys_, input_clock_);
  protocol::World drawn =
      Predicted(interpolation_.Shown(world, window_.now() - slow_time_.behind(),
                                     ground_.get()),
                prediction_, keys_.x, keys_.z, keys_.run);
  const auto* viewer = dynamic_cast<const Viewer*>(&connection);
  if (viewer != nullptr && viewer->character() != nullptr) {
    // The figure is the player's, but moves without a prediction, which knows
    // no slow scenes.
    drawn.set_you(Rehearsal::kId);
  }
  std::vector<Figure> figures = animator_.Update(drawn, step_, ground_.get());
  PlaceFigures(figures);
  attention_.Update(figures, step_);
  UpdateHarvests(connection);
  for (Figure& figure : figures) {
    figure.harvested.reset();
    if (const std::optional<Harvestable> node =
            figure.harvesting != 0 ? renderer_.NodeOf(figure.harvesting)
                                   : std::nullopt) {
      figure.harvested = {.at = node->at, .color = node->color};
    }
  }
  windows_.land_map.Follow(terrain, figures);
  const auto found = std::ranges::find_if(figures, &Figure::you);
  const Figure* you = found != figures.end() ? &*found : nullptr;
  now_.dead =
      viewer == nullptr && you != nullptr && you->to == protocol::MOTION_DEAD;
  if (now_.dead) {
    input_.Halt();
  }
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
    FollowWithCamera(*you);
    now_.here = you->position;
    if (!now_.dead) {
      storey = you->storey;
    }
  } else if (viewer != nullptr && !figures.empty()) {
    Figure& shown = figures.front();
    shown.variant = viewer->variant();
    Fit(shown);
    FollowWithCamera(shown);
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
  GoOnAttacking(connection, figures);
  if (ShowCinematic(world.sky(), terrain,
                    args_.view ? step_ : window_.step())) {
    return;
  }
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
          .count() -
      slow_time_.behind());
  renderer_.Animate(step_);
  sounds_.Hear(renderer_, terrain, land_, now_.here, camera_.camera(),
               renderer_.shown_sky());
  if (!glass_.idle()) {
    const world::Terminal& own = own_land_.terminals(glass_.terminal());
    sounds_.Hum(glass_.lit(),
                std::hypot(own.x() - now_.here.x, own.z() - now_.here.z));
  }
}

void App::Click(Link& connection, const Terrain& terrain) {
  const std::optional<Vector2> pointer = input_.PointerPosition();
  if (now_.dead && input_.ClickedWorld()) {
    input_.PressGround();
  }
  if (!pointer || now_.dead || cinema_.playing()) {
    return;
  }
  const protocol::World& world = connection.world();
  const bool rod = RodReach(content_.items, connection.inventory()) > 0.0f;
  // The game's terrain and drops are at rest, and the figures are as drawn.
  const Ray ray = GetScreenToWorldRay(*pointer, camera_.camera());
  const Ray drawn = GetScreenToWorldRay(*pointer, renderer_.camera());
  const Figure* npc =
      PickNpc(renderer_.figures(), drawn, now_.here, kTalkReach);
  const Figure* monster = npc == nullptr
                              ? PickMonster(renderer_.figures(), drawn,
                                            now_.here, Enemies(connection))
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
  } else if (const std::optional<int> glass =
                 PickTerminal(terrain, own_land_, ray, now_.here)) {
    now_.pointing = Pointing::kTerminal;
    now_.terminal = *glass;
  } else if (const std::optional<Harvestable> node =
                 renderer_.PickNode(ray, now_.here, kPointed)) {
    now_.pointing = Pointing::kNode;
    now_.pointed_node = node;
  }
  if (const Figure* anyone = PickAnyone(renderer_.figures(), drawn)) {
    now_.pointed = Who(*anyone);
  }
  const bool open = npc == nullptr && monster == nullptr &&
                    !now_.pointed_drop && knot == nullptr &&
                    now_.pointing != Pointing::kTerminal && !now_.pointed_node;
  if (open && input_.ClickedWorld()) {
    input_.PressGround();
  }
  const Figure* far = open ? FarNpc(drawn, terrain) : nullptr;
  if (far != nullptr) {
    now_.pointing = Pointing::kNpc;
    if (input_.ClickedGround()) {
      Greet(connection, *far);
      return;
    }
  }
  // Enemies are targets, which `monster` has. A battle has no names.
  const Figure* person = open && !Lands()[land_].battle
                             ? PickPlayer(renderer_.figures(), drawn, now_.here)
                             : nullptr;
  if (person != nullptr) {
    now_.pointing = Pointing::kNpc;
    // In a fight, a click beside the target lets go of it first.
    const bool idle = target_ == 0 && target_player_ == 0;
    if (input_.ClickedMenu() || (idle && input_.ClickedGround())) {
      windows_.Meet(*person);
      return;
    }
  }
  if (input_.ClickedGround()) {
    const std::optional<Vector3> water =
        rod ? PickWater(*ground_, ray) : std::nullopt;
    if (water) {
      protocol::Input fish = sent_;
      if (std::ranges::any_of(world.players(),
                              [&world](const protocol::Player& p) {
                                return p.id() == world.you() && p.has_fishing();
                              })) {
        fish.mutable_fish()->set_reel(true);
      } else {
        *fish.mutable_fish()->mutable_cast() =
            ToProtocol({.x = water->x, .z = water->z});
      }
      connection.Send(fish);
    } else if (!TouchScreen()) {
      // A tap keeps the target on a touch screen.
      LetGo();
    }
  } else if (!open && input_.ClickedWorld()) {
    if (now_.pointed_drop) {
      const Vector3& rest = now_.pointed_drop->rest;
      fetching_ = now_.pointed_drop->id;
      if (std::hypot(rest.x - now_.here.x, rest.z - now_.here.z) >
          kPromptReach) {
        WalkTo(connection,
               ground_->At(rest.x, rest.z).Under(rest.x, rest.y, rest.z));
      }
    } else if (knot != nullptr) {
      if (const Gate* gate = GateBetween(land_, knot->to)) {
        GoThrough(connection, *gate);
      }
    } else if (now_.pointing == Pointing::kTerminal) {
      Touch(now_.terminal);
    } else if (now_.pointed_node) {
      const Vector3& at = now_.pointed_node->at;
      gathering_ = now_.pointed_node->node;
      if (std::hypot(at.x - now_.here.x, at.z - now_.here.z) > kPromptReach) {
        WalkTo(connection, ground_->At(at.x, at.z).Under(at.x, at.y, at.z));
      }
    } else if (monster != nullptr) {
      Aim(*monster);
      // One swing for a click, and more while the button is down.
      attack_due_ = click_attacks_ = InReach(*monster);
    } else if (npc != nullptr) {
      Greet(connection, *npc);
    }
  }
  if (open && person == nullptr && far == nullptr && input_.WalkHere()) {
    WalkAlong(connection, ray, rod);
  }
}

void App::WalkAlong(Link& connection, const Ray& ray, bool rod) {
  const std::optional<Vector3> at = PickGround(*ground_, ray);
  if (!at) {
    return;
  }
  const Terrain& land = ground_->At(at->x, at->z);
  const Position to = land.Under(at->x, at->y, at->z);
  if (land.Walkable(to)) {
    WalkTo(connection, to);
    return;
  }
  const Vector3 wet = PickWater(*ground_, ray).value_or(*at);
  const Terrain& sea = ground_->At(wet.x, wet.z);
  // With a rod, the click has cast the line.
  if (!rod && !sea.shape().liquid.lava() && sea.Swimmable(wet.x, wet.z)) {
    WalkTo(connection, {.x = wet.x, .z = wet.z});
  }
}

void App::PickNext(const Link& connection) {
  if (!input_.PickedNext() || now_.dead || cinema_.playing()) {
    return;
  }
  const Figure* next =
      next_target_.Pick(renderer_.figures(),
                        {.camera = camera_.camera(),
                         .aspect = static_cast<float>(GetScreenWidth()) /
                                   static_cast<float>(GetScreenHeight()),
                         .hostility = Enemies(connection)},
                        GetTime());
  if (next != nullptr) {
    LetGo();
    Aim(*next);
  }
}

bool App::Attacking() const {
  // In deep water and on wings, the attack disc goes down.
  return !threshold_.taken() && !swims_ && !prediction_.flies() &&
         !cinema_.playing() &&
         (attack_due_ || click_attacks_ || hotbar_.HoldsAttack(input_) ||
          input_.AttackDiscHeld());
}

float App::Reach(const Figure& you) const {
  const auto weapon = content_.items.by_id.find(you.weapon);
  if (weapon != content_.items.by_id.end() && weapon->second.has_weapon()) {
    return weapon->second.weapon().reach();
  }
  const auto attack = content_.skills.by_id.find(content_.skills.attack);
  return attack != content_.skills.by_id.end() ? attack->second.effect().reach()
                                               : 0.0f;
}

bool App::InReach(const Figure& target) const {
  const auto you = std::ranges::find_if(renderer_.figures(), &Figure::you);
  return you != renderer_.figures().end() && you->storey == target.storey &&
         std::hypot(target.position.x - you->position.x,
                    target.position.z - you->position.z) <=
             Reach(*you) + target.girth;
}

void App::Aim(const Figure& target) {
  target_ = target.monster ? target.id : 0;
  target_player_ = target.monster ? 0 : target.id;
}

const Figure* App::FoeAtHand(const Link& connection) const {
  constexpr float kFindsFoe = 10.0f;
  const std::vector<Figure>& figures = renderer_.figures();
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (target_ != 0 || target_player_ != 0 || you == figures.end()) {
    return nullptr;
  }
  return NearestFoe(figures, *you, Enemies(connection), kFindsFoe);
}

void App::GoOnAttacking(const Link& connection,
                        std::span<const Figure> figures) {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (target_ != 0 || target_player_ != 0 || you == figures.end() ||
      !Attacking()) {
    return;
  }
  if (const Figure* foe =
          NearestFoe(figures, *you, Enemies(connection), Reach(*you))) {
    Aim(*foe);
  }
}

void App::Touch(int terminal) {
  const world::Terminal& own = own_land_.terminals(terminal);
  glass_.Touch(terminal, {own.x(), own.z()});
}

void App::PickUp(bool all) {
  if (now_.dead) {
    fetching_ = 0;
    return;
  }
  if (all && !now_.reached.empty()) {
    now_.item_action.emplace().set_pick_up_all(true);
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
    now_.item_action.emplace().set_pick_up(fetching_);
    fetching_ = 0;
  } else if (!destination_ ||
             std::hypot(destination_->x - drop->rest.x,
                        destination_->z - drop->rest.z) > kThere) {
    // Stopped, or sent elsewhere.
    fetching_ = 0;
  }
}

void App::ReachForNode(Link& connection) {
  if (gathering_ == 0) {
    return;
  }
  const std::optional<Harvestable> node = renderer_.NodeOf(gathering_);
  if (now_.dead || !node || node->gone) {
    gathering_ = 0;
    return;
  }
  const Vector3& at = node->at;
  if (std::hypot(at.x - now_.here.x, at.z - now_.here.z) <= kPromptReach) {
    Harvest(connection, gathering_);
    return;
  }
  // Stopped, or sent elsewhere.
  if (!destination_ ||
      std::hypot(destination_->x - at.x, destination_->z - at.z) > kThere) {
    gathering_ = 0;
  }
}

const Figure* App::FarNpc(const Ray& ray, const Terrain& terrain) const {
  const std::vector<Figure>& figures = renderer_.figures();
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (target_ != 0 || target_player_ != 0 || you == figures.end() ||
      PickPlayer(figures, ray, now_.here) != nullptr) {
    return nullptr;
  }
  const Figure* npc = PickNpc(figures, ray, now_.here, kPointed);
  if (npc == nullptr || npc->storey != you->storey) {
    return nullptr;
  }
  const Camera3D& camera = renderer_.camera();
  const looks::Sight sight(
      terrain, camera.position, Parting(camera),
      terrain.RoomWith(now_.here.x, now_.here.z, HouseRoom::kWall));
  constexpr float kFace = 0.3f;
  const Vector3 face =
      Vector3Add(npc->position, {0.0f, HeightOf(*npc) - kFace, 0.0f});
  return sight.Hides(face) ? nullptr : npc;
}

void App::Greet(Link& connection, const Figure& npc) {
  if (npc.animal) {
    WalkBeside(connection, npc, kPetInReach);
    petting_ = npc.id;
    petting_for_ = 0.0f;
  } else if (std::hypot(npc.position.x - now_.here.x,
                        npc.position.z - now_.here.z) <= kTalkReach) {
    windows_.game_menu.Close();
    windows_.Open(npc, connection.quests());
    ShowBoth(npc);
  } else {
    Approach(connection, npc);
  }
}

void App::Approach(Link& connection, const Figure& npc) {
  constexpr float kBeside = 2.0f;
  WalkBeside(connection, npc, kBeside);
  greeting_ = {.npc = npc.id,
               .stood = {.x = npc.position.x, .z = npc.position.z}};
}

void App::WalkBeside(Link& connection, const Figure& npc, float away) {
  const Vector3& at = npc.position;
  const float dx = now_.here.x - at.x;
  const float dz = now_.here.z - at.z;
  const float share = away / std::max(std::hypot(dx, dz), 0.01f);
  const Vector3 beside{at.x + dx * share, at.y, at.z + dz * share};
  const Position to =
      ground_->At(beside.x, beside.z).Under(beside.x, beside.y, beside.z);
  // A house can stand between them.
  constexpr float kAround = 1.5f;
  WalkTo(connection, ground_->WalkableBy(to, kAround).value_or(to));
}

void App::ReachForNpc(Link& connection) {
  // Meters that an NPC on a round gets ahead before the walk turns after them.
  constexpr float kStrolledOn = 1.0f;
  if (greeting_.npc == 0) {
    return;
  }
  const Figure* npc = NpcIn(renderer_.figures(), greeting_.npc);
  if (now_.dead || npc == nullptr) {
    greeting_ = {};
    return;
  }
  const float away =
      std::hypot(npc->position.x - now_.here.x, npc->position.z - now_.here.z);
  const bool stopped = !destination_;
  if (away <= kGreetReach || (stopped && away <= kTalkReach)) {
    Greet(connection, *npc);
    greeting_ = {};
  } else if (stopped) {
    greeting_ = {};
  } else if (std::hypot(npc->position.x - greeting_.stood.x,
                        npc->position.z - greeting_.stood.z) > kStrolledOn) {
    Approach(connection, *npc);
  }
}

void App::ReachForAnimal(Link& connection) {
  // Meters off the place beside it, and from it for one who has stopped.
  constexpr float kBeside = 0.1f;
  constexpr float kReach = 1.2f;
  // Seconds in which the animal hears of it and turns.
  constexpr float kTurnsRound = 0.3f;
  if (petting_ == 0) {
    return;
  }
  petting_for_ += window_.step();
  const std::vector<Figure>& figures = renderer_.figures();
  const auto animal = std::ranges::find_if(figures, [this](const Figure& f) {
    return f.animal && f.id == petting_;
  });
  const auto you = std::ranges::find_if(figures, &Figure::you);
  const auto pets = std::ranges::find_if(
      content_.emotes, [](const auto& e) { return e.second.needs_pet(); });
  if (now_.dead || animal == figures.end() || you == figures.end() ||
      pets == content_.emotes.end()) {
    petting_ = 0;
    return;
  }
  const float away = std::hypot(animal->position.x - now_.here.x,
                                animal->position.z - now_.here.z);
  const bool stands =
      you->to == protocol::MOTION_IDLE && petting_for_ > kSetOff;
  const bool beside =
      std::abs(away - kPetInReach) <= kBeside && petting_for_ > kTurnsRound;
  if (!beside && !stands) {
    return;
  }
  if (away <= kReach) {
    protocol::Input pet = sent_;
    pet.set_emote(pets->first);
    connection.Send(pet);
    destination_.reset();
  }
  petting_ = 0;
}

void App::Harvest(Link& connection, uint32_t node) {
  gathering_ = 0;
  destination_.reset();
  protocol::Input harvest = sent_;
  harvest.set_harvest(node);
  connection.Send(harvest);
}

void App::WalkTo(Link& connection, Position to) {
  if (cinema_.playing()) {
    return;
  }
  input_.Halt();
  protocol::Input walk = sent_;
  *walk.mutable_walk_to() = ToProtocol(to);
  connection.Send(walk);
  const float height = ground_->At(to).Height(to);
  destination_ =
      Vector3{to.x.metres(),
              to.storey == 0 ? std::max(height, Terrain::kSeaLevel) : height,
              to.z.metres()};
  walking_for_ = 0.0f;
  greeting_ = {};
  petting_ = 0;
  threshold_.Cancel();
}

void App::EndWalk() {
  destination_.reset();
  fetching_ = 0;
  gathering_ = 0;
  greeting_ = {};
  petting_ = 0;
}

void App::GoThrough(Link& connection, const Gate& gate) {
  if (!Opens(gate, flags_)) {
    if (threshold_.Offered() != gate.to) {
      WalkTo(connection, PositionOf(gate.place));
      return;
    }
    // The server says why it doesn't.
    protocol::Input through = sent_;
    through.set_through(static_cast<uint32_t>(gate.to));
    connection.Send(through);
    return;
  }
  const bool walking = destination_.has_value();
  threshold_.Ask(gate);
  // A walk to another place would leave the gate's reach.
  if (walking || !threshold_.taken()) {
    WalkTo(connection, PositionOf(gate.place));
    threshold_.Ask(gate);
  }
}

void App::Show(Link& connection, const Terrain& terrain) {
  flags_ = {connection.quests().flags().begin(),
            connection.quests().flags().end()};
  if (cinema_.showing()) {
    return;
  }
  renderer_.set_target(target_, target_player_);
  renderer_.set_destination(destination_);
  renderer_.OpenGates(land_, flags_);
  std::optional<Vector3> flag;
  if (const protocol::Duel& duel = connection.duel(); duel.has_flag()) {
    const Position at = FromProtocol(duel.flag());
    flag = Vector3{at.x.metres(), terrain.Height(at), at.z.metres()};
  }
  renderer_.set_flag(flag);
  telegraphs_.Update(slow_time_.Shown(connection.world()), step_,
                     now_.rival_of);
  renderer_.set_telegraphs(telegraphs_.shown());
}

}  // namespace nanommo
