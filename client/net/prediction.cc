#include "client/net/prediction.h"

#include <cmath>
#include <cstddef>

#include "server/world/walking.h"

namespace nanommo {

namespace {

// Meters. Larger errors are teleports and snap.
constexpr float kJump = 2.0f;

// Seconds to blend out an error, two server ticks.
constexpr float kClose = 0.1f;

// Five seconds of inputs. Older ones won't be acked.
constexpr std::size_t kMostPending = 100;

}  // namespace

void Prediction::Walk(const Terrain& terrain, uint32_t sequence,
                      float direction_x, float direction_z, bool run,
                      float seconds, float rise) {
  pending_.push_back({sequence, direction_x, direction_z, run, rise});
  if (pending_.size() > kMostPending) {
    pending_.pop_front();
  }
  if (placed_) {
    WalkAlong(terrain, at_, direction_x, direction_z, run, seconds, &built_,
              pace_, rise);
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
    WalkAlong(terrain, at_, keys.x, keys.z, keys.run, seconds, &built_, pace_,
              keys.rise);
    RoundOff(terrain, at_, &built_);
  }
  // Keep the drawn position and blend out the difference.
  if (placed_ && std::hypot(was.x - at_.x, was.z - at_.z) < kJump) {
    error_x_ += was.x - at_.x;
    error_z_ += was.z - at_.z;
    error_height_ += was.height - at_.height;
  } else {
    error_x_ = error_z_ = error_height_ = 0.0f;
    lead_x_ = lead_z_ = lead_height_ = 0.0f;
  }
  closing_ = std::hypot(error_x_, error_z_, error_height_) / kClose;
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
    player.set_drawn_height(prediction.shown_height());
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

void Prediction::Lead(const Terrain& terrain, float direction_x,
                      float direction_z, bool run, float seconds, float rise) {
  lead_x_ = lead_z_ = lead_height_ = 0.0f;
  if (!placed_ ||
      (direction_x == 0.0f && direction_z == 0.0f && !terrain.Swims(at_))) {
    return;
  }
  Position ahead = at_;
  WalkAlong(terrain, ahead, direction_x, direction_z, run, seconds, &built_,
            pace_, rise);
  lead_x_ = ahead.x - at_.x;
  lead_z_ = ahead.z - at_.z;
  lead_height_ = ahead.height - at_.height;
}

}  // namespace nanommo
