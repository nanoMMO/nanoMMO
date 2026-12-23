#include "client/render/wires.h"

#include <array>

namespace nanommo {

namespace {

// Initial radius, speed and acceleration of the wave, in meters and seconds.
constexpr float kStart = 1.5f;
constexpr float kSpeed = 16.0f;
constexpr float kGain = 30.0f;
// Extra meters past kReach for the soft edge to complete.
constexpr float kSettles = 60.0f;
// Pixels at a frame height of 1080.
constexpr float kWidth = 1.1f;

}  // namespace

void Wires::Turn(WireLook look, Vector2 from) {
  if (look == look_) {
    return;
  }
  before_ = look_;
  look_ = look;
  from_ = from;
  since_ = 0.0f;
}

void Wires::Update(float seconds) {
  if (!since_) {
    return;
  }
  *since_ += seconds;
  if (*reach() >= kReach + kSettles) {
    since_.reset();
  }
}

std::optional<float> Wires::reach() const {
  if (!since_) {
    return std::nullopt;
  }
  return kStart + kSpeed * *since_ + kGain * *since_ * *since_;
}

void Wires::Shade(Shader shader, int pixels) const {
  const std::optional<float> out = reach();
  const std::array<float, 4> wave = {
      from_.x, from_.y, out.value_or(2.0f * (kReach + kSettles)), kReach};
  const std::array<float, 3> wires = {
      static_cast<float>(look_), static_cast<float>(out ? before_ : look_),
      kWidth * static_cast<float>(pixels) / 1080.0f};
  SetShaderValue(shader, GetShaderLocation(shader, "wave"), wave.data(),
                 SHADER_UNIFORM_VEC4);
  SetShaderValue(shader, GetShaderLocation(shader, "wires"), wires.data(),
                 SHADER_UNIFORM_VEC3);
}

}  // namespace nanommo
