#include "client/scenery/breeze.h"

#include <cmath>

#include <raymath.h>

namespace nanommo {

void Breeze::Update(float seconds, Vector2 wind) {
  // In m/s, under which it's calm and keeps the last direction.
  constexpr float kCalm = 0.05f;
  clock_ += seconds;
  const float speed = Vector2Length(wind);
  force_ = 1.0f - std::exp(-speed / 3.5f);
  if (speed <= kCalm) {
    return;
  }
  way_ = Vector2Scale(wind, 1.0f / speed);
  // A sum, since a turn of the wind would throw clock * wind about.
  const float run = (1.0f + 1.3f * speed) * seconds;
  const auto wrapped = [](float at) {
    return at - kRepeats * std::floor(at / kRepeats);
  };
  drift_ = {wrapped(drift_.x + way_.x * run), wrapped(drift_.y + way_.y * run)};
}

}  // namespace nanommo
