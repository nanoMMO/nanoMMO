#include "client/sound/quake.h"

#include <array>

#include "client/sound/matter.h"

namespace nanommo {

namespace {

// Decays are for a repeat of length 1.
constexpr std::array<Band, 9> kBody = {{
    {.hertz = 62.0f, .level = -0.4f, .decay = 0.095f, .attack = 0.006f},
    {.hertz = 120.0f, .level = -0.2f, .decay = 0.1f, .attack = 0.005f},
    {.hertz = 230.0f, .level = 1.0f, .decay = 0.085f, .attack = 0.004f},
    {.hertz = 450.0f, .level = -3.0f, .decay = 0.06f, .attack = 0.003f},
    {.hertz = 900.0f, .level = -1.5f, .decay = 0.05f, .attack = 0.002f},
    {.hertz = 1800.0f, .level = 1.2f, .decay = 0.042f, .attack = 0.002f},
    {.hertz = 3600.0f, .level = 0.4f, .decay = 0.038f, .attack = 0.002f},
    {.hertz = 7200.0f, .level = -4.1f, .decay = 0.034f, .attack = 0.002f},
    {.hertz = 13000.0f, .level = -24.0f, .decay = 0.03f, .attack = 0.002f},
}};

struct Repeat {
  float at;
  float gain;
  float length;
};

constexpr std::array<Repeat, 3> kRepeats = {{
    {.at = 0.0f, .gain = 1.0f, .length = 1.9f},
    {.at = 0.075f, .gain = 0.55f, .length = 1.52f},
    {.at = 0.16f, .gain = 0.3f, .length = 1.9f},
}};

}  // namespace

Samples Quake(Noise& noise) {
  Samples mix;
  std::array<Band, 7> crack{};
  float hertz = 220.0f;
  for (Band& band : crack) {
    band = {.hertz = hertz,
            .level = hertz > 6000.0f ? -4.0f : 0.0f,
            .decay = 0.004f + 1.2f / hertz,
            .attack = 0.0003f};
    hertz *= 2.0f;
  }
  AddBurst(mix, noise, 0.0f, crack, 0.85f);
  for (const Repeat& repeat : kRepeats) {
    std::array<Band, 9> bands = kBody;
    for (Band& band : bands) {
      band.decay *= repeat.length;
    }
    Samples body;
    AddBurst(body, noise, 0.0f, bands);
    Roughen(body, noise, 55.0f, 0.45f);
    Mix(mix, body, repeat.at, repeat.gain);
  }
  AddThump(mix, 0.0f, 340.0f, 62.0f, 0.03f, 0.114f, 0.4f);
  AddGrains(mix, noise, 0.012f,
            {.count = 95,
             .over = 0.25f,
             .low = 350.0f,
             .high = 3200.0f,
             .periods = 1.6f,
             .skew = 2.2f},
            0.4f);
  Saturate(mix, 1.4f);
  Normalize(mix, 0.95f);
  return mix;
}

Samples Debris(Noise& noise, float seconds, int count) {
  Samples debris;
  AddGrains(debris, noise, 0.0f,
            {.count = count,
             .over = 0.4f * seconds,
             .low = 260.0f,
             .high = 3000.0f,
             .periods = 1.4f,
             .skew = 2.4f},
            1.0f);
  Normalize(debris, 0.6f);
  return debris;
}

}  // namespace nanommo
