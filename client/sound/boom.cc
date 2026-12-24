#include "client/sound/boom.h"

#include <algorithm>
#include <array>
#include <cstddef>

#include "client/sound/matter.h"

namespace nanommo {

namespace {

constexpr std::array<Band, 5> kCrack = {{
    {.hertz = 180.0f, .level = 0.0f, .decay = 0.007f, .attack = 0.0005f},
    {.hertz = 700.0f, .level = -2.0f, .decay = 0.005f, .attack = 0.0003f},
    {.hertz = 1700.0f, .level = 0.0f, .decay = 0.005f, .attack = 0.0003f},
    {.hertz = 3800.0f, .level = 0.0f, .decay = 0.005f, .attack = 0.0003f},
    {.hertz = 8500.0f, .level = -3.0f, .decay = 0.004f, .attack = 0.0003f},
}};

// Decays are for a Force of length 1.
constexpr std::array<Band, 8> kBody = {{
    {.hertz = 55.0f, .level = 1.8f, .decay = 0.075f, .attack = 0.004f},
    {.hertz = 95.0f, .level = 0.0f, .decay = 0.055f, .attack = 0.003f},
    {.hertz = 210.0f, .level = 2.6f, .decay = 0.02f, .attack = 0.002f},
    {.hertz = 430.0f, .level = -1.9f, .decay = 0.018f, .attack = 0.002f},
    {.hertz = 950.0f, .level = 1.4f, .decay = 0.03f, .attack = 0.002f},
    {.hertz = 2000.0f, .level = 1.4f, .decay = 0.038f, .attack = 0.002f},
    {.hertz = 4000.0f, .level = -1.2f, .decay = 0.036f, .attack = 0.002f},
    {.hertz = 7800.0f, .level = -10.0f, .decay = 0.03f, .attack = 0.002f},
}};

void AddBody(Samples& mix, Noise& noise, float at, float gain, float length) {
  std::array<Band, 8> bands = kBody;
  for (Band& band : bands) {
    band.decay *= length;
  }
  Samples body;
  AddBurst(body, noise, 0.0f, bands);
  Roughen(body, noise, 90.0f, 0.35f);
  Mix(mix, body, at, gain);
}

}  // namespace

Samples Boom(Noise& noise, const Force& force) {
  Samples mix;
  AddBurst(mix, noise, 0.0f, kCrack, 0.8f * force.crack);
  AddBody(mix, noise, 0.0f, 1.0f, force.length);
  if (force.echoes) {
    AddBody(mix, noise, 0.07f, 0.5f, 0.9f * force.length);
    AddBody(mix, noise, 0.15f, 0.28f, force.length);
  }
  // Under 90 Hz within 6 ms.
  AddThump(mix, 0.0f, 190.0f, 66.0f, 0.006f, 0.03f * force.length, 0.42f);
  Saturate(mix, 1.4f);
  Normalize(mix, 1.0f);
  // Noise starts at full level, which clicks.
  constexpr std::size_t kRamp = 8;
  for (std::size_t i = 0; i < std::min(kRamp, mix.size()); ++i) {
    mix[i] *= static_cast<float>(i) / static_cast<float>(kRamp);
  }
  return mix;
}

}  // namespace nanommo
