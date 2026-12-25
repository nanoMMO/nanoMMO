#include "client/sound/pyrotechnics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>

#include "client/sound/layers.h"
#include "client/sound/matter.h"

namespace nanommo {

namespace {

constexpr float kTau = 2.0f * std::numbers::pi_v<float>;

constexpr std::array<Band, 7> kBoom = {{
    {.hertz = 45.0f, .level = -7.0f, .decay = 0.18f, .attack = 0.006f},
    {.hertz = 90.0f, .level = 1.0f, .decay = 0.17f, .attack = 0.004f},
    {.hertz = 180.0f, .level = 3.0f, .decay = 0.14f, .attack = 0.002f},
    {.hertz = 360.0f, .level = 1.0f, .decay = 0.1f, .attack = 0.001f},
    {.hertz = 720.0f, .level = -2.0f, .decay = 0.07f, .attack = 0.0008f},
    {.hertz = 1500.0f, .level = -4.0f, .decay = 0.05f, .attack = 0.0005f},
    {.hertz = 3200.0f, .level = -7.0f, .decay = 0.035f, .attack = 0.0004f},
}};

struct Reflection {
  float at;
  float gain;
};

}  // namespace

Samples Liftoff(uint32_t seed) {
  Noise noise(seed);
  Samples mix;
  constexpr std::array<Band, 4> kPuff = {{
      {.hertz = 70.0f, .level = 0.0f, .decay = 0.1f, .attack = 0.004f},
      {.hertz = 160.0f, .level = -2.0f, .decay = 0.07f, .attack = 0.003f},
      {.hertz = 420.0f, .level = -8.0f, .decay = 0.05f, .attack = 0.002f},
      {.hertz = 1200.0f, .level = -16.0f, .decay = 0.06f, .attack = 0.004f},
  }};
  AddBurst(mix, noise, 0.0f, kPuff, 0.8f);
  AddThump(mix, 0.0f, 150.0f, 52.0f, 0.04f, 0.13f, 0.9f);
  Mix(mix, Whoosh(noise, 1.1f, 700.0f, 2300.0f, 0.25f), 0.02f, 0.22f);
  // The whistle, which wavers and drops as the shell slows down.
  const float pitch = noise.Between(1500.0f, 1900.0f);
  const float waver = noise.Between(17.0f, 23.0f);
  Samples whistle(static_cast<std::size_t>(SamplesIn(1.35f)), 0.0f);
  Oscillator voice;
  Oscillator over;
  for (std::size_t i = 0; i < whistle.size(); ++i) {
    const float t = Seconds(i);
    const float share = t / 1.35f;
    const float hertz = pitch * (1.0f + 0.35f * std::sqrt(share)) *
                        (1.0f - 0.3f * share * share) *
                        (1.0f + 0.012f * std::sin(kTau * waver * t));
    const float level = Swell(share, 0.35f) * (1.0f - 0.3f * noise.Uniform());
    whistle[i] = level * (voice.Next(hertz) + 0.25f * over.Next(2.01f * hertz));
  }
  Mix(mix, whistle, 0.05f, 0.1f);
  Saturate(mix, 1.3f);
  Normalize(mix, 0.8f);
  FadeOut(mix);
  return mix;
}

Samples ShellBurst(uint32_t seed) {
  Noise noise(seed);
  Samples mix;
  constexpr std::array<Band, 4> kCrack = {{
      {.hertz = 500.0f, .level = 0.0f, .decay = 0.012f, .attack = 0.0003f},
      {.hertz = 1400.0f, .level = 0.0f, .decay = 0.009f, .attack = 0.0003f},
      {.hertz = 3500.0f, .level = -3.0f, .decay = 0.007f, .attack = 0.0003f},
      {.hertz = 8000.0f, .level = -8.0f, .decay = 0.005f, .attack = 0.0003f},
  }};
  AddBurst(mix, noise, 0.0f, kCrack, 1.1f);
  Samples body;
  AddBurst(body, noise, 0.0f, kBoom, 1.0f);
  Roughen(body, noise, 38.0f, 0.55f);
  Mix(mix, body, 0.0f, 1.0f);
  AddThump(mix, 0.0f, 190.0f, noise.Between(54.0f, 62.0f), 0.04f, 0.16f, 0.8f);
  Saturate(mix, 1.8f);
  Normalize(mix, 1.0f);
  // Off the hills and the walls, duller each time.
  std::array<Reflection, 4> back = {{{noise.Between(0.16f, 0.2f), 0.34f},
                                     {noise.Between(0.31f, 0.37f), 0.26f},
                                     {noise.Between(0.52f, 0.62f), 0.17f},
                                     {noise.Between(0.86f, 1.0f), 0.11f}}};
  Samples dull = mix;
  Samples sum = mix;
  for (const Reflection& reflection : back) {
    float held = 0.0f;
    for (float& sample : dull) {
      held += 0.16f * (sample - held);
      sample = held;
    }
    Mix(sum, dull, reflection.at, 1.1f * reflection.gain);
  }
  // The roll that is left over the land.
  Samples roll = Hiss(noise, 3.8f, 210.0f, 0.7f, Pass::kLow, 0.1f, 0.85f);
  Roughen(roll, noise, 7.0f, 0.35f);
  Mix(sum, roll, 0.05f, 0.6f);
  Mix(sum, Hiss(noise, 2.4f, 5200.0f, 0.8f, Pass::kBand, 0.25f, 0.55f), 0.15f,
      0.035f);
  Normalize(sum, 0.95f);
  FadeOut(sum);
  return sum;
}

Samples Sparkles(uint32_t seed) {
  Noise noise(seed);
  Samples mix;
  AddGrains(mix, noise, 0.0f,
            {.count = 190,
             .over = 0.42f,
             .low = 1300.0f,
             .high = 6500.0f,
             .periods = 2.2f,
             .skew = 2.6f},
            0.8f);
  AddGrains(mix, noise, 0.0f,
            {.count = 45,
             .over = 0.45f,
             .low = 260.0f,
             .high = 900.0f,
             .periods = 1.3f,
             .skew = 2.0f},
            0.9f);
  Saturate(mix, 1.5f);
  Normalize(mix, 0.7f);
  FadeOut(mix);
  return mix;
}

}  // namespace nanommo
