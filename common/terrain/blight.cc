#include "common/terrain/blight.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

#include "common/terrain/noise.h"

namespace nanommo {

namespace {

// The oldest place and the furthest reach along the way that the patch crept,
// and its half width at both, as shares of the radius.
constexpr float kOldest = -0.5f;
constexpr float kBehind = 0.42f;
constexpr float kAhead = 1.4f;
constexpr float kWide = 0.74f;
constexpr float kNarrow = 0.3f;

// Depths of the bays and the teeth in the border, and their wavelengths in
// meters. The bays are deepest ahead, long and narrow along the way.
constexpr float kBays = 1.1f;
constexpr float kBayAlong = 3.4f;
constexpr float kBayAcross = 1.1f;
constexpr float kTeeth = 0.14f;
constexpr float kTooth = 0.6f;

// Share of the growth in which the cells spread. The rest is for the last ones
// to rise.
constexpr float kSpreads = 0.86f;

}  // namespace

float StrengthAt(const Blighted& patch, float x, float z) {
  const float turn = 2.0f * std::numbers::pi_v<float> *
                     static_cast<float>(Hash(patch.id, 3, 5) & 0xffff) /
                     65536.0f;
  const float dx = (x - patch.x) / patch.radius;
  const float dz = (z - patch.z) / patch.radius;
  const float along = dx * std::cos(turn) + dz * std::sin(turn);
  const float across = dz * std::cos(turn) - dx * std::sin(turn);
  const float went = std::clamp((along - kOldest) / kAhead, 0.0f, 1.0f);
  const float u = (along - kOldest) / (along < kOldest ? kBehind : kAhead);
  const float v = across / std::lerp(kWide, kNarrow, went);
  const float out = std::hypot(u, v);
  const float bay =
      0.5f + 0.5f * Noise(patch.id + 311, along * patch.radius / kBayAlong,
                          across * patch.radius / kBayAcross);
  const float tooth =
      0.5f + 0.5f * Noise(patch.id + 77, x / kTooth, z / kTooth);
  return 1.0f -
         out * (1.0f + kBays * (0.35f + 0.65f * went) * bay + kTeeth * tooth);
}

float CoveredFrom(float strength) {
  return kSpreads * std::clamp(1.0f - strength, 0.0f, 1.0f);
}

bool Covers(const Blighted& patch, float x, float z) {
  if (std::hypot(x - patch.x, z - patch.z) >= patch.radius) {
    return false;
  }
  const float strength = StrengthAt(patch, x, z);
  return strength > 0.0f && patch.grown > CoveredFrom(strength);
}

}  // namespace nanommo
