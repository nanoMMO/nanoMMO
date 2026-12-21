#include "client/net/prediction.h"

#include <cmath>
#include <cstddef>

#include "server/world/walking.h"

namespace nanommo {

namespace {

// A correction further than this, in metres, is a jump, such as through a
// gate, and isn't faded.
constexpr float kJump = 2.0f;

// How long a correction takes to close, at an even pace: two of the server's
// ticks, which moves you steadily while it steers you, as its worlds come once
// a tick, and one can come up to a tick late.
constexpr float kClose = 0.1f;

// Five seconds of ticks: a server that hasn't acked any of them for longer,
// say while a world hands its players over, won't, and they'd pile up.
constexpr std::size_t kMostPending = 100;

}  // namespace

void Prediction::Walk(const Terrain& terrain, uint32_t sequence,
                      float direction_x, float direction_z, bool run,
                      float seconds) {
  pending_.push_back({sequence, direction_x, direction_z, run});
  if (pending_.size() > kMostPending) {
    pending_.pop_front();
  }
  if (placed_) {
    WalkAlong(terrain, x_, z_, direction_x, direction_z, run, seconds, &built_,
              pace_);
  }
}

void Prediction::Correct(const Terrain& terrain, Position at, uint32_t acked,
                         float seconds) {
  while (!pending_.empty() && pending_.front().sequence <= acked) {
    pending_.pop_front();
  }
  const Coordinate was_x = x_;
  const Coordinate was_z = z_;
  x_ = at.x;
  z_ = at.z;
  for (const Keys& keys : pending_) {
    WalkAlong(terrain, x_, z_, keys.x, keys.z, keys.run, seconds, &built_, pace_);
  }
  // What we drew a moment ago stays where it was, and fades into the new.
  if (placed_ && std::hypot(was_x - x_, was_z - z_) < kJump) {
    error_x_ += was_x - x_;
    error_z_ += was_z - z_;
  } else {
    error_x_ = 0.0f;
    error_z_ = 0.0f;
    lead_x_ = 0.0f;
    lead_z_ = 0.0f;
  }
  closing_ = std::hypot(error_x_, error_z_) / kClose;
  placed_ = true;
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
    }
  }
  return shown;
}

void Prediction::Settle(float seconds) {
  const float error = std::hypot(error_x_, error_z_);
  if (error <= closing_ * seconds) {
    error_x_ = 0.0f;
    error_z_ = 0.0f;
    return;
  }
  const float left = 1.0f - closing_ * seconds / error;
  error_x_ *= left;
  error_z_ *= left;
}

void Prediction::Lead(const Terrain& terrain, float direction_x,
                      float direction_z, bool run, float seconds) {
  lead_x_ = 0.0f;
  lead_z_ = 0.0f;
  if (!placed_ || (direction_x == 0.0f && direction_z == 0.0f)) {
    return;
  }
  Coordinate x = x_;
  Coordinate z = z_;
  WalkAlong(terrain, x, z, direction_x, direction_z, run, seconds, &built_,
            pace_);
  lead_x_ = x - x_;
  lead_z_ = z - z_;
}

}  // namespace nanommo
