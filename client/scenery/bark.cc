#include "client/scenery/bark.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace nanommo {

Rind RindOf(world::Bark::Kind bark, Rind usual) {
  switch (bark) {
    case world::Bark::GROOVED:
      return Rind::kGrooved;
    case world::Bark::SCALED:
      return Rind::kScaled;
    case world::Bark::BANDED:
      return Rind::kBanded;
    default:
      return usual;
  }
}

int GroovesOf(float radius) {
  // Meters between two grooves.
  constexpr float kApart = 0.16f;
  const float round = 2.0f * std::numbers::pi_v<float> * radius / kApart;
  return 4 * std::clamp(static_cast<int>(std::lround(round / 4.0f)), 1, 15);
}

Vector2 BarkGrain(Rind rind, float grooves, float along) {
  return {64.0f * static_cast<float>(rind) + 1.0f + grooves, along};
}

}  // namespace nanommo
