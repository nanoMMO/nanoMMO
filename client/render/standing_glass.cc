#include "client/render/standing_glass.h"

#include <algorithm>

namespace nanommo {

namespace {

constexpr float kFades = 0.8f;

}  // namespace

void StandingGlass::Touch(int terminal, Vector2 at) {
  if (terminal_) {
    return;
  }
  terminal_ = terminal;
  at_ = at;
  since_ = 0.0f;
  over_.reset();
}

void StandingGlass::Update(float seconds, WireLook own, Vector2 here,
                           Wires& wires) {
  if (!terminal_) {
    wires.Turn(own, here);
    return;
  }
  since_ += seconds;
  if (over_) {
    *over_ += seconds;
    // A look that the player chooses meanwhile takes over.
    if (own != WireLook::kPicture) {
      wires.Turn(own, here);
    }
    if (!wires.reach() && *over_ >= kFades) {
      terminal_.reset();
    }
    return;
  }
  if (since_ < kHolds) {
    wires.Turn(own == WireLook::kPicture ? WireLook::kOver : own, at_);
    return;
  }
  over_ = 0.0f;
  if (own == WireLook::kPicture) {
    wires.Recall(at_);
  }
}

float StandingGlass::lit() const {
  if (!terminal_) {
    return 0.0f;
  }
  const float in = std::min(since_ / kFades, 1.0f);
  return over_ ? std::max(in - *over_ / kFades, 0.0f) : in;
}

}  // namespace nanommo
