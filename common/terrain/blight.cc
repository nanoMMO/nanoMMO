#include "common/terrain/blight.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "common/terrain/noise.h"

namespace nanommo {

namespace {

// Amplitudes and wavelengths in meters of the noise along the border.
constexpr float kBays = 0.34f;
constexpr float kBay = 1.9f;
constexpr float kTeeth = 0.16f;
constexpr float kTooth = 0.7f;

// Share of the growth in which the cells spread. The rest is for the last ones
// to rise.
constexpr float kSpreads = 0.86f;

}  // namespace

float StrengthAt(const Blighted& patch, float x, float z) {
  const float out = std::hypot(x - patch.x, z - patch.z) / patch.radius;
  const float ragged = kBays * Noise(patch.id + 311, x / kBay, z / kBay) +
                       kTeeth * Noise(patch.id + 77, x / kTooth, z / kTooth);
  const float most = (1.0f + kBays + kTeeth) * out;
  return 1.0f - most + ragged * std::min(out, 1.0f);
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
