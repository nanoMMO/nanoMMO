#include "client/render/wires.h"

#include <array>
#include <cmath>

namespace nanommo {

namespace {

// Initial radius, speed and acceleration of the wave, in meters and seconds.
constexpr float kStart = 1.5f;
constexpr float kSpeed = 16.0f;
constexpr float kGain = 30.0f;
// Extra meters past kReach for the soft edge to complete.
constexpr float kSettles = 60.0f;
// Seconds to kReach + kSettles.
const float kTakes =
    (std::sqrt(kSpeed * kSpeed + 4.0f * kGain * (Wires::kReach + kSettles)) -
     kSpeed) /
    (2.0f * kGain);
// Pixels at a frame height of 1080.
constexpr float kWidth = 1.1f;

float ReachAt(float since) {
  return kStart + kSpeed * since + kGain * since * since;
}

}  // namespace

void Wires::Turn(WireLook look, Vector2 from) {
  if (look == look_) {
    return;
  }
  before_ = look_;
  look_ = look;
  from_ = from;
  since_ = 0.0f;
  back_ = false;
}

void Wires::Recall(Vector2 to) {
  if (look_ == WireLook::kPicture) {
    return;
  }
  before_ = look_;
  look_ = WireLook::kPicture;
  from_ = to;
  since_ = kTakes;
  back_ = true;
}

void Wires::Update(float seconds) {
  if (!since_) {
    return;
  }
  *since_ += back_ ? -seconds : seconds;
  if (back_ ? *since_ <= 0.0f : ReachAt(*since_) >= kReach + kSettles) {
    since_.reset();
    back_ = false;
  }
}

std::optional<float> Wires::reach() const {
  if (!since_) {
    return std::nullopt;
  }
  return ReachAt(*since_);
}

void Wires::Shade(Shader shader, int pixels) const {
  const std::optional<float> out = reach();
  const std::array<float, 4> wave = {
      from_.x, from_.y, out.value_or(2.0f * (kReach + kSettles)), kReach};
  // The shader has the look inside the wave before the look outside.
  const WireLook inside = back_ ? before_ : look_;
  const WireLook outside = back_ || !out ? look_ : before_;
  const std::array<float, 3> wires = {
      static_cast<float>(inside), static_cast<float>(outside),
      kWidth * static_cast<float>(pixels) / 1080.0f};
  SetShaderValue(shader, GetShaderLocation(shader, "wave"), wave.data(),
                 SHADER_UNIFORM_VEC4);
  SetShaderValue(shader, GetShaderLocation(shader, "wires"), wires.data(),
                 SHADER_UNIFORM_VEC3);
}

}  // namespace nanommo
