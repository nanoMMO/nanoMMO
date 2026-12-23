#include "client/net/prediction.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "common/protocol/positions.h"
#include "server/world/air.h"
#include "server/world/walking.h"

namespace nanommo {

namespace {

// Meters. Larger errors are teleports and snap.
constexpr float kJump = 2.0f;

// The same around a dash, which the server can start or refuse on its own when
// the client didn't expect it, as after a swing.
constexpr float kDashed = 8.0f;

// Seconds to blend out an error, two server ticks.
constexpr float kClose = 0.1f;

// Five seconds of inputs. Older ones won't be acked.
constexpr std::size_t kMostPending = 100;

}  // namespace

void Prediction::Step(const Terrain& terrain, Position& at, Air& air,
                      const Keys& keys, float seconds) const {
  CoolDown(air.dash, seconds);
  Move(terrain, at, air, keys, seconds, &built_, pace_);
}

void Prediction::Walk(const Terrain& terrain, uint32_t sequence,
                      const Keys& keys, float seconds) {
  pending_.push_back({sequence, keys});
  if (pending_.size() > kMostPending) {
    pending_.pop_front();
  }
  if (placed_) {
    Step(terrain, at_, air_, keys, seconds);
  }
}

void Prediction::Correct(const Terrain& terrain, Position at, uint32_t acked,
                         float seconds, const Air& air) {
  while (!pending_.empty() && pending_.front().sequence <= acked) {
    pending_.pop_front();
  }
  const Position was = at_;
  const bool flew = Aloft(at_, air_);
  const bool dashed = air_.dash.left > 0.0f;
  at_ = at;
  air_ = air;
  for (const Sent& sent : pending_) {
    Step(terrain, at_, air_, sent.keys, seconds);
  }
  const float most = dashed || air_.dash.left > 0.0f ? kDashed : kJump;
  // Keep the drawn position and blend out the difference.
  if (placed_ && std::hypot(was.x - at_.x, was.z - at_.z) < most) {
    error_x_ += was.x - at_.x;
    error_z_ += was.z - at_.z;
    error_height_ += flew || Aloft(at_, air_)
                         ? terrain.Level(was) - terrain.Level(at_)
                         : was.height - at_.height;
  } else {
    error_x_ = error_z_ = error_height_ = 0.0f;
    lead_x_ = lead_z_ = lead_height_ = 0.0f;
    lead_storey_ = 0;
    drawn_x_ = at_.x.metres();
    drawn_z_ = at_.z.metres();
  }
  closing_ = std::hypot(error_x_, error_z_, error_height_) / kClose;
  placed_ = true;
}

std::pair<Position, Air> OwnIn(const protocol::World& world,
                               const protocol::Player& you) {
  Position at = PositionOf(you);
  const Dash dash{.left = world.dash().left(),
                  .cooldown = world.dash().cooldown(),
                  .yaw = world.dash().yaw(),
                  .presses = world.dash().presses(),
                  .count = you.dashes()};
  Air air{.presses = world.jumps(), .dash = dash};
  if (world.has_air()) {
    const protocol::Air& sent = world.air();
    at.x = Coordinate::FromMillimetres(sent.x_mm());
    at.z = Coordinate::FromMillimetres(sent.z_mm());
    at.height = Coordinate::FromMillimetres(sent.height_mm());
    air = {.climb = sent.climb(),
           .drift_x = sent.drift_x(),
           .drift_z = sent.drift_z(),
           .early = sent.early(),
           .late = sent.late(),
           .held = sent.held(),
           .wings = sent.wings(),
           .presses = world.jumps(),
           .dash = dash};
  }
  return {at, air};
}

protocol::World Predicted(const protocol::World& world,
                          const Prediction& prediction, float direction_x,
                          float direction_z, bool run) {
  protocol::World shown = world;
  if (!prediction.placed()) {
    return shown;
  }
  for (protocol::Player& player : *shown.mutable_players()) {
    if (player.id() != shown.you()) {
      continue;
    }
    player.set_drawn_x(prediction.shown_x());
    player.set_drawn_z(prediction.shown_z());
    player.set_drawn_height(prediction.shown_height());
    player.set_storey(prediction.shown_storey());
    player.set_dashes(prediction.dash().count);
    if (shown.steered()) {
      continue;
    }
    const protocol::Motion motion = player.motion();
    if (motion == protocol::MOTION_IDLE || motion == protocol::MOTION_WALK ||
        motion == protocol::MOTION_RUN) {
      const bool moving = direction_x != 0.0f || direction_z != 0.0f;
      player.set_motion(!moving ? protocol::MOTION_IDLE
                        : run   ? protocol::MOTION_RUN
                                : protocol::MOTION_WALK);
      if (moving) {
        player.set_yaw(std::atan2(direction_x, direction_z));
      }
      if (prediction.dash().left > 0.0f) {
        player.set_yaw(prediction.dash().yaw);
      }
    }
  }
  return shown;
}

void Prediction::Settle(float seconds) {
  const float error = std::hypot(error_x_, error_z_, error_height_);
  if (error <= closing_ * seconds) {
    error_x_ = error_z_ = error_height_ = 0.0f;
    return;
  }
  const float left = 1.0f - closing_ * seconds / error;
  error_x_ *= left;
  error_z_ *= left;
  error_height_ *= left;
}

void Prediction::HoldDrawn() {
  error_x_ = drawn_x_ - at_.x.metres() - lead_x_;
  error_z_ = drawn_z_ - at_.z.metres() - lead_z_;
  closing_ = std::hypot(error_x_, error_z_, error_height_) / kClose;
}

void Prediction::Lead(const Terrain& terrain, const Keys& keys, float seconds) {
  LookAhead(terrain, keys, seconds);
  drawn_x_ = shown_x();
  drawn_z_ = shown_z();
}

void Prediction::LookAhead(const Terrain& terrain, const Keys& keys,
                           float seconds) {
  lead_x_ = lead_z_ = lead_height_ = 0.0f;
  lead_storey_ = 0;
  const bool pressed = std::exchange(led_, keys.jumps) != keys.jumps;
  aloft_ = Aloft(at_, air_);
  const uint32_t dashes = dash_.count;
  if (!placed_ ||
      (keys.x == 0.0f && keys.z == 0.0f && !aloft_ &&
       keys.jumps == air_.presses && keys.dashes == air_.dash.presses &&
       air_.dash.left <= 0.0f && !terrain.Swims(at_))) {
    dash_ = air_.dash;
    CoolDown(dash_, seconds);
    return;
  }
  Position ahead = at_;
  Air air = air_;
  Step(terrain, ahead, air, keys, seconds);
  lead_x_ = ahead.x - at_.x;
  lead_z_ = ahead.z - at_.z;
  lead_height_ = ahead.height - at_.height;
  dash_ = air.dash;
  if (dash_.left > 0.0f && dash_.count != dashes) {
    HoldDrawn();
  }
  if (!aloft_ && !Aloft(ahead, air)) {
    return;
  }
  lead_storey_ = ahead.storey - at_.storey;
  if (!std::exchange(aloft_, true) && pressed) {
    // The press came within the tick. Rises from the ground without a leap.
    error_height_ -= lead_height_;
    closing_ = std::hypot(error_x_, error_z_, error_height_) / kClose;
  }
  // Level at the shown place.
  const float level = terrain.Level(ahead) + error_height_;
  const float rest = terrain.Rest({.x = ahead.x + error_x_,
                                   .z = ahead.z + error_z_,
                                   .storey = ahead.storey});
  lead_height_ = level - rest - error_height_ - at_.height.metres();
}

}  // namespace nanommo
