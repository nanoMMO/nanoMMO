#include "client/sound/loot.h"

#include <array>
#include <cstdint>

#include "client/sound/layers.h"
#include "client/sound/matter.h"

namespace nanommo {

namespace {

// Leather that gives way under a small weight.
void AddPat(Samples& mix, Noise& noise, float at, float gain) {
  const std::array<Band, 4> pat = {
      {{.hertz = noise.Between(130.0f, 170.0f),
        .level = 2.0f,
        .decay = 0.022f,
        .attack = 0.004f},
       {.hertz = noise.Between(320.0f, 420.0f),
        .level = 0.0f,
        .decay = 0.016f,
        .attack = 0.003f},
       {.hertz = 900.0f, .level = -9.0f, .decay = 0.014f, .attack = 0.004f},
       {.hertz = 2400.0f, .level = -19.0f, .decay = 0.02f, .attack = 0.008f}}};
  AddBurst(mix, noise, at, pat, gain);
}

}  // namespace

Samples PickUp(uint32_t seed) {
  // Seconds.
  constexpr float kLands = 0.02f;
  Noise noise(seed);
  Samples taken;
  AddPat(taken, noise, kLands, 1.0f);
  AddPat(taken, noise, kLands + noise.Between(0.06f, 0.08f), 0.4f);
  // The rustle of the leather.
  AddGrains(taken, noise, 0.0f,
            {.count = 60,
             .over = 0.05f,
             .low = 1200.0f,
             .high = 4200.0f,
             .periods = 1.6f},
            0.05f);
  FadeOut(taken);
  Normalize(taken, 0.7f);
  return taken;
}

}  // namespace nanommo
