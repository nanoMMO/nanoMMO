#include "client/net/prediction.h"

#include <cmath>
#include <cstddef>

#include "server/world/walking.h"

namespace nanommo {

namespace {

// In meters, past which a correction is a jump, such as through a gate.
constexpr float kJump = 2.0f;

// In seconds, two of the server's ticks.
constexpr float kClose = 0.1f;

// Five seconds of ticks, past which they won't be acked.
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
    WalkAlong(terrain, at_, direction_x, direction_z, run, seconds, &built_,
              pace_);
    RoundOff(terrain, at_, &built_);
  }
}

void Prediction::Correct(const Terrain& terrain, Position at, uint32_t acked,
                         float seconds) {
  while (!pending_.empty() && pending_.front().sequence <= acked) {
    pending_.pop_front();
  }
  const Position was = at_;
  at_ = at;
  for (const Keys& keys : pending_) {
    WalkAlong(terrain, at_, keys.x, keys.z, keys.run, seconds, &built_, pace_);
    RoundOff(terrain, at_, &built_);
  }
  // What we drew a moment ago stays where it was, and fades into the new.
  if (placed_ && std::hypot(was.x - at_.x, was.z - at_.z) < kJump) {
    error_x_ += was.x - at_.x;
    error_z_ += was.z - at_.z;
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
    player.set_storey(prediction.storey());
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
  Position ahead = at_;
  WalkAlong(terrain, ahead, direction_x, direction_z, run, seconds, &built_,
            pace_);
  lead_x_ = ahead.x - at_.x;
  lead_z_ = ahead.z - at_.z;
}

}  // namespace nanommo
