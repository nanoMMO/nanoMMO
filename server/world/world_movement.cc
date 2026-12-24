#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <optional>
#include <utility>
#include <vector>

#include "tracy/Tracy.hpp"

#include "common/content/skills.h"
#include "common/protocol/messages.h"
#include "server/net/interest.h"
#include "server/world/field.h"
#include "server/world/world.h"
#include "server/world/world_helpers.h"

namespace nanommo {

namespace {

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
                     float dash_yaw) {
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
  if (attack && !player.input_attack && player.motion != Motion::kDead) {
    if (const absl::Status stands = Stands(scene_.terrain(), player);
        !stands.ok()) {
      scene_.Refuse(id, SentenceOf(stands));
    }
  }
  player.input_x = x;
  player.input_z = z;
  player.input_run = run;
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
         nanommo::InTheAir(scene_.terrain(), At(found->second),
                           found->second.air);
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
  const std::vector<Position> way = paths_->Route(
      scene_.terrain(), At(player), to, Paths::Swims::kYes, blights_.Around());
  player.way.assign(way.begin(), way.end());
}

bool World::WantsDash(const Player& player) const {
  return player.input_dashes != player.air.dash.presses &&
         CanDash(scene_.terrain(), At(player), player.air.dash,
                 player.stats.pace);
}

void World::Move(Player& player, std::chrono::nanoseconds time) {
  Go(player, player.input_x, player.input_z, player.input_run, time);
}

void World::Go(Player& player, float to_x, float to_z, bool run,
               std::chrono::nanoseconds time) {
  Position at = At(player);
  if (player.waits && (player.air.dash.left > 0.0f ||
                       nanommo::InTheAir(scene_.terrain(), at, player.air))) {
    return;
  }
  const bool swims = scene_.terrain().Swims(at);
  const uint32_t dashed = player.air.dash.count;
  const bool dashing = player.air.dash.left > 0.0f;
  nanommo::Move(scene_.terrain(), at, player.air,
                {.x = to_x,
                 .z = to_z,
                 .run = run,
                 .rise = player.input_rise,
                 .jumps = player.input_jumps,
                 .jump = player.input_jump,
                 .dashes = player.input_dashes,
                 .dash_yaw = player.input_dash_yaw},
                std::chrono::duration<float>(time).count(), &scene_.built(),
                player.stats.pace);
  // From the actual displacement, since a blocked move leaves the player idle.
  // From the input for a swimmer, whom the current moves, in the air and in a
  // dash.
  const bool dashes = dashing || player.air.dash.count != dashed;
  const bool keyed = swims || dashes || Aloft(at, player.air);
  const float dx = keyed ? to_x : at.x - player.x;
  const float dz = keyed ? to_z : at.z - player.z;
  if (dx == 0.0f && dz == 0.0f) {
    player.motion = Motion::kIdle;
  } else {
    player.motion = run ? Motion::kRun : Motion::kWalk;
    player.yaw = std::atan2(dx, dz);
  }
  if (player.air.dash.left > 0.0f) {
    player.yaw = player.air.dash.yaw;
  }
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
  if (!scene_.terrain().Swims(at) && !Aloft(at, player.air)) {
    player.air.presses = player.input_jumps;
    return;
  }
  if (player.waits && Aloft(at, player.air)) {
    return;
  }
  nanommo::Move(
      scene_.terrain(), at, player.air,
      {.jumps = player.input_jumps, .dashes = dash.presses, .may_jump = false},
      std::chrono::duration<float>(time).count(), &scene_.built(),
      player.stats.pace);
  MoveTo(player, at);
}

void World::Follow(Player& player, std::deque<Position>& way,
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
    Go(player, (next.x - x) / distance * share, (next.z - z) / distance * share,
       true, time);
    if (player.x == x && player.z == z) {
      way.clear();
      return;
    }
  }
  if (distance <= step) {
    way.pop_front();
  }
}

void World::Approach(Player& player, float reach,
                     std::chrono::nanoseconds time) {
  player.steered = true;
  const std::optional<Position> to = Target(player, kAnyDistance);
  if (!to) {
    return;
  }
  // Repath at an interval, as the target moves.
  if (!paths_->Straight(scene_.terrain(), At(player), *to)) {
    player.chase_left -= time;
    if (player.chase_left <= std::chrono::nanoseconds::zero()) {
      const std::vector<Position> way =
          paths_->Route(scene_.terrain(), At(player), *to, Paths::Swims::kNo,
                        blights_.Around());
      player.chase.assign(way.begin(), way.end());
      player.chase_left = kChaseAgain;
    }
    if (!player.chase.empty()) {
      Follow(player, player.chase, time);
      return;
    }
  }
  player.chase.clear();
  const float distance = std::hypot(to->x - player.x, to->z - player.z);
  const float step =
      player.stats.pace.run * std::chrono::duration<float>(time).count();
  const float share =
      std::clamp((distance - reach * kCloseIn) / step, 0.0f, 1.0f);
  const Position from = At(player);
  Go(player, (to->x - player.x) / distance * share,
     (to->z - player.z) / distance * share, true, time);
  // Stops at the shore, since a swimmer can't use the skill.
  const Position at = At(player);
  if (scene_.terrain().shape().liquid.lava() ? scene_.terrain().Depth(at) > 0.0f
                                             : scene_.terrain().Swims(at)) {
    MoveTo(player, from);
    player.motion = Motion::kIdle;
  }
}

std::optional<Position> World::Target(const Player& player, float reach) const {
  if (player.target_player == 0 &&
      (battlefield_.field() == nullptr || monsters_.contains(player.target))) {
    const std::optional<Position> at =
        Within(monsters_, player.target, player, reach);
    return at && scene_.Reaches(At(player), *at, reach) ? at : std::nullopt;
  }
  if (player.target_player == 0) {
    const entt::registry& units = battlefield_.field()->units();
    const entt::entity unit = battlefield_.field()->Find(player.target);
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
      at = Position{.x = tower->x, .z = tower->z};
    }
    if (!at || Distance(player, *at) > reach) {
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

void World::Stride(Player& player, const skills::Effect& effect) {
  if (effect.strides_size() == 0) {
    return;
  }
  const float ahead = AheadAt(
      effect, std::chrono::duration<float, std::milli>(player.cast).count());
  Position at = At(player);
  Walk(scene_.terrain(), at,
       InsideEdge(scene_.terrain(),
                  player.cast_x + std::sin(player.yaw) * ahead),
       InsideEdge(scene_.terrain(),
                  player.cast_z + std::cos(player.yaw) * ahead),
       &scene_.built());
  MoveTo(player, at);
}

bool World::CanRide(const Player& player) const {
  return !Lands()[player.land].battle &&
         (player.air.wings ||
          !scene_.terrain().InTown(player.x.metres(), player.z.metres())) &&
         !scene_.terrain().Swims(At(player));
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
  if (nanommo::InTheAir(scene_.terrain(), At(player), player.air)) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't get on in the air."));
  }
  scene_.Interrupt(id, player);
  player.riding = true;
  scene_.Dress(player);
  return absl::OkStatus();
}

}  // namespace nanommo
