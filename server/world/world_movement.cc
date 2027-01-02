#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

#include "tracy/Tracy.hpp"

#include "common/content/skills.h"
#include "common/protocol/messages.h"
#include "server/world/air.h"
#include "server/world/bodies.h"
#include "server/world/cells.h"
#include "server/world/field.h"
#include "server/world/walking.h"
#include "server/world/world.h"
#include "server/world/world_helpers.h"

namespace nanommo {

namespace {

// Positions are rounded to centimeters after a step.
constexpr float kRoundsOff = 0.01f;

// Meters. A dash aims at the first corner of a path that is farther.
constexpr float kPassesCorners = 1.0f;

// m/s, of a player who makes room for others.
constexpr float kAsideSpeed = 0.8f;
constexpr float kAsideInAFight = 2.5f;

// Share of the way aside that a tick goes at most, which settles a crowd.
constexpr float kSettles = 0.5f;

bool Fights(const Player& player) {
  return player.motion == Motion::kSkill || player.input_attack ||
         player.no_mount > std::chrono::nanoseconds::zero();
}

Body BodyOf(uint32_t id, const Player& player) {
  return {.id = id,
          .at = At(player),
          .room = RoomOf(player.stats.pace),
          .stood = std::chrono::duration<float>(player.stood).count(),
          .fights = Fights(player)};
}

float LengthOf(Position from, const std::deque<Position>& way) {
  float length = 0.0f;
  for (const Position& to : way) {
    length += std::hypot(to.x - from.x, to.z - from.z);
    from = to;
  }
  return length;
}

// Whether a step aside would end or spoil what the player does.
bool Busy(const Player& player) {
  return player.emote != 0 || player.sitting.seat != 0 ||
         player.crafting != 0 || player.harvest.node != 0 ||
         player.fishing.has_value();
}

template <typename Unit>
std::optional<Position> Within(const IdMap<Unit>& units, uint32_t id,
                               const Player& player, float reach) {
  const auto found = units.find(id);
  if (found == units.end() || found->second.motion == Motion::kDead ||
      Distance(player, found->second) > reach) {
    return std::nullopt;
  }
  return At(found->second);
}

}  // namespace

void World::SetInput(uint32_t id, float x, float z, bool run, bool attack,
                     float rise, uint32_t jumps, bool jump, uint32_t dashes,
                     float dash_yaw, bool back) {
  const auto found = scene_.players().find(id);
  if (found == scene_.players().end() || !std::isfinite(x) ||
      !std::isfinite(z) || !std::isfinite(rise) || !std::isfinite(dash_yaw)) {
    return;
  }
  // Also stops a modified client from exceeding the speed.
  const float length = std::hypot(x, z);
  if (length > 1.0f) {
    x /= length;
    z /= length;
  }
  Player& player = found->second;
  if (attack && !player.input_attack && player.motion != Motion::kDead &&
      player.sitting.seat == 0) {
    if (const absl::Status stands = Stands(ground(), player); !stands.ok()) {
      scene_.Refuse(id, SentenceOf(stands));
    }
  }
  player.input_x = x;
  player.input_z = z;
  player.input_run = run;
  player.input_back = back;
  player.input_attack = attack;
  player.input_rise = std::clamp(rise, -1.0f, 1.0f);
  player.input_jumps = jumps;
  player.input_jump = jump;
  player.input_dashes = dashes;
  player.input_dash_yaw = dash_yaw;
  if (!std::exchange(player.counts_presses, true)) {
    player.air.presses = jumps;
    player.air.dash.presses = dashes;
  }
}

void World::Wait(uint32_t id) {
  if (const auto found = scene_.players().find(id);
      found != scene_.players().end()) {
    found->second.waits = true;
  }
}

bool World::InTheAir(uint32_t id) const {
  const auto found = scene_.players().find(id);
  return found != scene_.players().end() && !found->second.air.wings &&
         nanommo::InTheAir(ground(), At(found->second), found->second.air);
}

bool World::Dashing(uint32_t id) const {
  const auto found = scene_.players().find(id);
  return found != scene_.players().end() && found->second.air.dash.left > 0.0f;
}

void World::SetBehind(uint32_t id, std::chrono::nanoseconds behind) {
  const auto found = scene_.players().find(id);
  if (found != scene_.players().end()) {
    found->second.behind = behind;
  }
}

void World::WalkTo(uint32_t id, Position to) {
  ZoneScoped;
  const auto found = scene_.players().find(id);
  if (found == scene_.players().end() ||
      found->second.motion == Motion::kDead) {
    return;
  }
  Player& player = found->second;
  const std::vector<Position> way = WayTo(player, to, Paths::Swims::kYes);
  player.way.assign(way.begin(), way.end());
}

std::vector<Position> World::WayTo(const Player& player, Position to,
                                   Paths::Swims swims) {
  // Meters beside the reach of a fire, for a walker who cuts a corner.
  constexpr float kBeside = 0.4f;
  std::vector<Shunned> shunned;
  shunned.reserve(fires_.size());
  for (const Position& fire : fires_) {
    shunned.push_back({.middle = PlaceOf(fire), .reach = kFireReach + kBeside});
  }
  for (const Blights& blights : blights_) {
    std::ranges::move(blights.Around(), std::back_inserter(shunned));
  }
  return paths_->Route(ground(), FeetOf(player), to, swims, shunned);
}

bool World::WantsDash(const Player& player) const {
  return player.input_dashes != player.air.dash.presses &&
         CanDash(ground(), At(player), player.air.dash, player.stats.pace);
}

void World::Move(uint32_t id, Player& player, std::chrono::nanoseconds time) {
  Go(id, player, player.input_x, player.input_z, player.input_run,
     player.input_back, time);
}

void World::Go(uint32_t id, Player& player, float to_x, float to_z, bool run,
               bool back, std::chrono::nanoseconds time) {
  Position at = At(player);
  if (player.waits && (player.air.dash.left > 0.0f ||
                       nanommo::InTheAir(ground(), at, player.air))) {
    return;
  }
  const bool swims = ground().At(at).Swims(at);
  const uint32_t dashed = player.air.dash.count;
  const bool dashing = player.air.dash.left > 0.0f;
  Keys keys{.x = to_x,
            .z = to_z,
            .run = run,
            .back = back,
            .rise = player.input_rise,
            .jumps = player.input_jumps,
            .jump = player.input_jump,
            .dashes = player.input_dashes,
            .dash_yaw = player.input_dash_yaw};
  PassOthers(bodies_, BodyOf(id, player), player.air, keys);
  const bool backs = Backs(ground(), at, player.air, keys, player.stats.pace);
  nanommo::Move(ground(), at, player.air, keys,
                std::chrono::duration<float>(time).count(), &scene_.built(),
                player.stats.pace);
  // From the actual displacement, since a blocked move leaves the player idle.
  // From the input for a swimmer, whom the current moves, in the air and in a
  // dash.
  const bool dashes = dashing || player.air.dash.count != dashed;
  const bool keyed = swims || dashes || Aloft(at, player.air);
  const float dx = keyed ? to_x : at.x - player.x;
  const float dz = keyed ? to_z : at.z - player.z;
  // RoundOff() shifts a standing player by up to half a centimeter.
  const bool stands = keyed ? dx == 0.0f && dz == 0.0f
                            : at.x.centimetres() == player.x.centimetres() &&
                                  at.z.centimetres() == player.z.centimetres();
  if (stands) {
    player.motion = Motion::kIdle;
  } else if (backs && !dashes) {
    player.motion = Motion::kBack;
    player.yaw = std::atan2(-dx, -dz);
  } else {
    player.motion = run ? Motion::kRun : Motion::kWalk;
    player.yaw = std::atan2(dx, dz);
  }
  if (player.air.dash.left > 0.0f) {
    player.yaw = player.air.dash.yaw;
  }
  MoveTo(player, at);
}

void World::Gather() {
  std::vector<Body> bodies;
  for (const auto& [id, player] : scene_.players()) {
    if (player.motion != Motion::kDead && !player.unseen) {
      bodies.push_back(BodyOf(id, player));
    }
  }
  bodies_.Fill(std::move(bodies));
  large_bodies_.clear();
  for (const auto& [id, monster] : monsters_) {
    if (monster.girth > 0.0f && monster.motion != Motion::kDead) {
      large_bodies_.push_back({.at = At(monster), .girth = monster.girth});
    }
  }
}

void World::MakeRoom(uint32_t id, Player& player,
                     std::chrono::nanoseconds time) {
  if (player.motion == Motion::kWalk || player.motion == Motion::kRun ||
      player.motion == Motion::kBack || player.air.dash.left > 0.0f) {
    player.stood = std::chrono::nanoseconds::zero();
    return;
  }
  // As in Gather(), to compare with the others.
  const Body body = BodyOf(id, player);
  player.stood += time;
  Position at = At(player);
  if (player.motion == Motion::kDead || player.unseen || Busy(player) ||
      Aloft(at, player.air) || ground().At(at).Swims(at)) {
    return;
  }
  const Place aside = bodies_.Aside(body);
  const Place out = OutOf(large_bodies_, body);
  Place way{.x = aside.x + out.x, .z = aside.z + out.z};
  const float distance = std::hypot(way.x, way.z);
  if (distance == 0.0f) {
    return;
  }
  const float step = (body.fights ? kAsideInAFight : kAsideSpeed) *
                     std::chrono::duration<float>(time).count();
  const float share = std::min(step / distance, kSettles);
  way = {.x = share * way.x, .z = share * way.z};
  if (StepsOff(ground(), at, way.x, way.z)) {
    return;
  }
  Walk(ground(), at, at.x + way.x, at.z + way.z, &scene_.built());
  RoundOff(ground(), at, &scene_.built());
  MoveTo(player, at);
}

void World::Drift(Player& player, std::chrono::nanoseconds time) {
  Position at = At(player);
  Dash& dash = player.air.dash;
  dash.left = 0.0f;
  // A press in a normal swing waits for its blow.
  if (player.motion != Motion::kSkill || !player.effect.weapon()) {
    dash.presses = player.input_dashes;
  }
  if (!ground().At(at).Swims(at) && !Aloft(at, player.air)) {
    player.air.presses = player.input_jumps;
    return;
  }
  if (player.waits && Aloft(at, player.air)) {
    return;
  }
  nanommo::Move(
      ground(), at, player.air,
      {.jumps = player.input_jumps, .dashes = dash.presses, .may_jump = false},
      std::chrono::duration<float>(time).count(), &scene_.built(),
      player.stats.pace);
  MoveTo(player, at);
}

Place World::Towards(const Player& player, Position to) const {
  const Place from = PlaceOf(At(player));
  const Place next = Round(scene_.built(), from, PlaceOf(to));
  const float x = next.x - from.x;
  const float z = next.z - from.z;
  const float distance = std::max(std::hypot(x, z), 0.001f);
  return {.x = x / distance, .z = z / distance};
}

void World::Follow(uint32_t id, Player& player, std::deque<Position>& way,
                   std::chrono::nanoseconds time) {
  player.steered = true;
  const Position next = way.front();
  const float distance = std::hypot(next.x - player.x, next.z - player.z);
  const float step =
      player.stats.pace.run * std::chrono::duration<float>(time).count();
  if (distance > 0.0f) {
    const float share = std::min(distance / step, 1.0f);
    const Coordinate x = player.x;
    const Coordinate z = player.z;
    const auto [ahead_x, ahead_z] = Towards(player, next);
    Go(id, player, ahead_x * share, ahead_z * share, true, false, time);
    // A corner this close is reached, while a longer way is blocked.
    if (player.x == x && player.z == z && distance > kRoundsOff) {
      way.clear();
      return;
    }
  }
  if (distance <= step) {
    way.pop_front();
  }
}

void World::RunOn(uint32_t id, Player& player, float yaw,
                  std::chrono::nanoseconds time) {
  player.steered = true;
  const Dash& dash = player.air.dash;
  player.input_dash_yaw = dash.left > 0.0f ? dash.yaw : yaw;
  Go(id, player, std::sin(player.input_dash_yaw),
     std::cos(player.input_dash_yaw), true, false, time);
}

void World::DashOnTheWay(uint32_t id, Player& player,
                         std::chrono::nanoseconds time) {
  float yaw = 0.0f;
  if (player.air.dash.left <= 0.0f) {
    const DashRules& rules = ground().At(At(player)).shape().dash;
    const Pace& pace = player.stats.pace;
    if (LengthOf(At(player), player.way) <=
        rules.distance * pace.dash + rules.lasts * pace.run) {
      player.way.clear();
      Move(id, player, time);
      return;
    }
    const auto ahead =
        std::ranges::find_if(player.way, [&player](const Position& corner) {
          return std::hypot(corner.x - player.x, corner.z - player.z) >
                 kPassesCorners;
        });
    const Position& to = ahead != player.way.end() ? *ahead : player.way.back();
    yaw = std::atan2(to.x - player.x, to.z - player.z);
  }
  RunOn(id, player, yaw, time);
  if (player.air.dash.left <= 0.0f) {
    const std::vector<Position> way =
        WayTo(player, player.way.back(), Paths::Swims::kYes);
    player.way.assign(way.begin(), way.end());
  }
}

void World::Approach(uint32_t id, Player& player, float reach,
                     std::chrono::nanoseconds time) {
  player.steered = true;
  const std::optional<Position> to = Target(player, kAnyDistance);
  if (!to) {
    return;
  }
  // Repath at an interval, as the target moves.
  if (!paths_->Straight(ground(), At(player), *to)) {
    player.chase_left -= time;
    if (player.chase_left <= std::chrono::nanoseconds::zero()) {
      const std::vector<Position> way = WayTo(player, *to, Paths::Swims::kNo);
      player.chase.assign(way.begin(), way.end());
      player.chase_left = kChaseAgain;
    }
    if (!player.chase.empty()) {
      Follow(id, player, player.chase, time);
      return;
    }
  }
  player.chase.clear();
  const float distance = std::hypot(to->x - player.x, to->z - player.z);
  const float step =
      player.stats.pace.run * std::chrono::duration<float>(time).count();
  const float share = std::clamp(
      (distance - TargetGirth(player) - reach * kCloseIn) / step, 0.0f, 1.0f);
  const Position from = At(player);
  const auto [ahead_x, ahead_z] = Towards(player, *to);
  Go(id, player, ahead_x * share, ahead_z * share, true, false, time);
  // Stops at the shore, since a swimmer can't use the skill.
  const Position at = At(player);
  const Terrain& tile = ground().At(at);
  if (tile.shape().liquid.lava() ? tile.Depth(at) > 0.0f : tile.Swims(at)) {
    MoveTo(player, from);
    player.motion = Motion::kIdle;
  }
}

float World::TargetGirth(const Player& player) const {
  if (player.target_player != 0) {
    return 0.0f;
  }
  if (const auto found = monsters_.find(player.target);
      found != monsters_.end()) {
    return found->second.girth;
  }
  if (battlefield_.field() == nullptr) {
    return 0.0f;
  }
  const Field& field = *battlefield_.field();
  const entt::registry& units = field.units();
  const entt::entity unit = field.Find(field.InFrontOf(player.target));
  if (unit == entt::null) {
    return 0.0f;
  }
  if (const Monster* boss = units.try_get<Monster>(unit)) {
    return boss->girth;
  }
  const Tower* tower = units.try_get<Tower>(unit);
  return tower != nullptr ? tower->girth : 0.0f;
}

std::optional<Position> World::Target(const Player& player, float reach) const {
  reach += TargetGirth(player);
  if (player.target_player == 0 &&
      (battlefield_.field() == nullptr || monsters_.contains(player.target))) {
    const std::optional<Position> at =
        Within(monsters_, player.target, player, reach);
    return at && scene_.Reaches(At(player), *at, reach) ? at : std::nullopt;
  }
  if (player.target_player == 0) {
    const Field& field = *battlefield_.field();
    const entt::registry& units = field.units();
    const entt::entity unit = field.Find(field.InFrontOf(player.target));
    if (unit == entt::null ||
        !Fights(units.get<Side>(unit).faction, player.faction)) {
      return std::nullopt;
    }
    std::optional<Position> at;
    if (const Monster* boss = units.try_get<Monster>(unit)) {
      if (boss->motion != Motion::kDead) {
        at = At(*boss);
      }
    } else if (const Tower* tower = units.try_get<Tower>(unit);
               tower != nullptr && !units.all_of<Razed>(unit)) {
      at = At(*tower);
    }
    if (!at || !scene_.Reaches(At(player), *at, reach)) {
      return std::nullopt;
    }
    return at;
  }
  // Lag-compensated, like the hits.
  if (!Within(scene_.players(), player.target_player, player, kAnyDistance)) {
    return std::nullopt;
  }
  const Position seen = Seen(player, player.target_player);
  if (!scene_.Reaches(At(player), seen, reach)) {
    return std::nullopt;
  }
  return seen;
}

Position World::Seen(const Player& player, uint32_t other) const {
  if (player.behind > std::chrono::nanoseconds::zero()) {
    if (const std::optional<Position> then =
            history_.At(other, scene_.clock() - player.behind)) {
      return *then;
    }
  }
  return At(scene_.players().at(other));
}

void World::Aim(Player& player, float reach) {
  if (const std::optional<Position> at = Target(player, reach)) {
    player.yaw = std::atan2(at->x - player.x, at->z - player.z);
  }
}

void World::Stride(Player& player, const skills::Effect& effect,
                   std::chrono::nanoseconds before) {
  if (effect.strides_size() == 0) {
    return;
  }
  const auto ahead = [&effect](std::chrono::nanoseconds cast) {
    return AheadAt(effect,
                   std::chrono::duration<float, std::milli>(cast).count());
  };
  Position at = At(player);
  Position from{.x = player.cast_x, .z = player.cast_z};
  float metres = ahead(player.cast);
  if (effect.closes()) {
    // By the step since the last tick, since what's cut off here stays off.
    from = at;
    metres -= ahead(before);
    if (const std::optional<Position> target = Target(player, kAnyDistance)) {
      // From the target's edge, in meters.
      constexpr float kShort = 1.2f;
      const float gap = (target->x - at.x) * std::sin(player.yaw) +
                        (target->z - at.z) * std::cos(player.yaw);
      metres =
          std::min(metres, std::max(gap - kShort - TargetGirth(player), 0.0f));
    }
  }
  const Position to = ground().Inside(from.x + std::sin(player.yaw) * metres,
                                      from.z + std::cos(player.yaw) * metres);
  Walk(ground(), at, to.x, to.z, &scene_.built());
  MoveTo(player, at);
}

bool World::CanRide(const Player& player) const {
  const Terrain& tile = ground().At(At(player));
  const auto& land = Lands()[player.land];
  return !land.battle && !land.dungeon &&
         (player.air.wings ||
          !tile.InTown(player.x.metres(), player.z.metres())) &&
         !tile.Swims(At(player));
}

absl::Status World::Ride(uint32_t id) {
  const auto found = scene_.players().find(id);
  if (found == scene_.players().end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("You aren't playing."));
  }
  Player& player = found->second;
  if (player.air.wings) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't get off in the air."));
  }
  if (player.sitting.seat != 0) {
    return Stands(ground(), player);
  }
  if (player.riding) {
    scene_.Dismount(player);
    return absl::OkStatus();
  }
  if (player.inventory.At(Worn(items::SLOT_MOUNT)) == nullptr) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You have no mount to ride."));
  }
  if (!CanRide(player)) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't ride here."));
  }
  if (player.no_mount > std::chrono::nanoseconds::zero() ||
      dueling_.Begun(id)) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't get on in a fight with another player."));
  }
  if (nanommo::InTheAir(ground(), At(player), player.air)) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't get on in the air."));
  }
  scene_.Interrupt(id, player);
  player.riding = true;
  scene_.Dress(player);
  return absl::OkStatus();
}

}  // namespace nanommo
