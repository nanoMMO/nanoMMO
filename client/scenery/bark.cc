#include "client/scenery/bark.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace nanommo {

namespace {

// Of Face::grain's x from one kind of bark to the next.
constexpr float kRinds = 64.0f;

}  // namespace

Rind RindOf(world::Bark::Kind bark, Rind usual) {
  switch (bark) {
    case world::Bark::GROOVED:
      return Rind::kGrooved;
    case world::Bark::SCALED:
      return Rind::kScaled;
    case world::Bark::BANDED:
      return Rind::kBanded;
    case world::Bark::CHARRED:
      return Rind::kCharred;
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
  return {kRinds * static_cast<float>(rind) + 1.0f + grooves, along};
}

Vector2 SawnGrain(Vector2 from_heart) {
  // The kind and the meters in a step, as in bark.glsl.
  constexpr float kSawn = 5.0f;
  constexpr float kStep = 0.02f;
  return {kRinds * (kSawn + 0.5f) + from_heart.x / kStep, from_heart.y};
}

std::vector<Face> TakeBark(std::vector<Face>& faces) {
  const auto bark = std::ranges::stable_partition(
      faces, [](const Face& face) { return face.grain[0].x < kRinds; });
  std::vector<Face> taken(bark.begin(), bark.end());
  faces.erase(bark.begin(), bark.end());
  return taken;
}

}  // namespace nanommo
