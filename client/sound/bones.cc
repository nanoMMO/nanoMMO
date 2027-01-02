#include "client/sound/bones.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "client/sound/matter.h"

namespace nanommo {

namespace {

// The hollow of a thigh bone and that of a finger, in Hz.
constexpr float kLong = 620.0f;
constexpr float kShort = 1900.0f;
constexpr float kGravity = 9.8f;

struct Clack {
  /// Middle of the band of the hollow, in Hz.
  float hollow;
  float gain;
};

// Noise in four bands that is gone within 15 ms, too soon for a pitch. The gap
// between the hollow and the edge is what tells bone from wood.
void AddClack(Samples& mix, Noise& noise, float at, const Clack& clack) {
  // Seconds. Hard things touch twice.
  const float again = noise.Between(0.0018f, 0.0045f);
  const float second = noise.Between(0.3f, 0.65f);
  const float hollow = clack.hollow * noise.Between(0.9f, 1.1f);
  const std::array<Band, 4> bands = {{
      {.hertz = 0.5f * hollow, .level = -11.0f, .decay = 0.0035f},
      {.hertz = hollow, .level = 0.0f, .decay = 0.0032f, .attack = 0.0002f},
      {.hertz = std::min(3.4f * hollow, 5200.0f),
       .level = noise.Between(-4.0f, 0.0f),
       .decay = 0.0017f,
       .attack = 0.0001f},
      {.hertz = std::min(6.5f * hollow, 9500.0f),
       .level = -9.0f,
       .decay = 0.0009f,
       .attack = 0.0001f},
  }};
  AddBurst(mix, noise, at, bands, clack.gain);
  AddBurst(mix, noise, at + again, bands, second * clack.gain);
}

float Hollow(Noise& noise, float low, float high) {
  return low * std::pow(high / low, noise.Uniform());
}

// Clacks of a bone that lands at `at` from `high` meters, and of the bounces.
void AddFall(Samples& mix, Noise& noise, float hollow, float high, float at,
             float gain) {
  // Seconds in the air, and the gain, below which it lies still.
  constexpr float kStill = 0.012f;
  constexpr float kFaintest = 0.03f;
  float up = 2.0f * std::sqrt(2.0f * high / kGravity);
  while (gain > kFaintest && up > kStill) {
    AddClack(mix, noise, at,
             {.hollow = hollow * noise.Between(0.9f, 1.12f), .gain = gain});
    // Speed after the bounce over the speed before it.
    const float keeps = noise.Between(0.28f, 0.46f);
    up *= keeps;
    gain *= 1.15f * keeps;
    at += up;
  }
}

}  // namespace

Samples Clatter(Noise& noise, int clacks) {
  Samples clatter;
  float at = 0.0f;
  float apart = noise.Between(0.02f, 0.028f);
  float gain = 1.0f;
  for (int i = 0; i < clacks; ++i) {
    const float hollow =
        i == 0 ? Hollow(noise, 750.0f, 1000.0f) : Hollow(noise, 950.0f, kShort);
    AddClack(clatter, noise, at, {.hollow = hollow, .gain = gain});
    at += apart * noise.Between(0.8f, 1.2f);
    apart *= 1.18f;
    gain = (i == 0 ? 0.62f : 0.8f * gain) * noise.Between(0.85f, 1.1f);
  }
  Normalize(clatter, 1.0f);
  FadeOut(clatter);
  return clatter;
}

Samples Rattle(Noise& noise) {
  Samples rattle;
  const int clacks = 3 + static_cast<int>(noise.Between(0.0f, 2.99f));
  float at = noise.Between(0.004f, 0.015f);
  for (int i = 0; i < clacks; ++i) {
    AddClack(rattle, noise, at,
             {.hollow = Hollow(noise, 1000.0f, 2300.0f),
              .gain = noise.Between(0.35f, 1.0f)});
    at += noise.Between(0.012f, 0.038f);
  }
  Normalize(rattle, 1.0f);
  FadeOut(rattle);
  return rattle;
}

Samples Crumble(const Remains& remains, uint32_t seed) {
  constexpr int kPieces = 5;
  constexpr int kBones = 13;
  constexpr float kPerson = 1.8f;
  Noise noise(seed);
  const float down = std::max(remains.down, 0.1f);
  const int joints = static_cast<int>(std::lround(10.0f * down));
  // Long bones are hollow at a lower pitch.
  const float deep = std::pow(kPerson / remains.height, 0.45f);
  const auto bone = [&] { return deep * Hollow(noise, kLong, kShort); };
  Samples mix;
  Mix(mix, Clatter(noise, 5), 0.0f, 0.7f);
  for (int i = 0; i < kPieces; ++i) {
    const float high = noise.Between(0.25f, 0.95f) * remains.height;
    AddFall(mix, noise, bone(), high, std::sqrt(2.0f * high / kGravity),
            noise.Between(0.4f, 0.75f));
  }
  for (int i = 1; i <= joints; ++i) {
    const float share = static_cast<float>(i) / static_cast<float>(joints + 1);
    AddClack(mix, noise, down * std::sqrt(share) + noise.Between(-0.03f, 0.03f),
             {.hollow = bone(), .gain = 0.12f + 0.25f * share});
  }
  for (int i = 0; i < kBones; ++i) {
    const float late = 0.13f * static_cast<float>(i) / kBones;
    AddFall(mix, noise, bone(), noise.Between(0.08f, 0.5f),
            down - 0.03f + late * noise.Between(0.7f, 1.3f),
            noise.Between(0.45f, 1.0f));
  }
  constexpr std::array<Band, 2> kGround = {{
      {.hertz = 130.0f, .level = -6.0f, .decay = 0.03f, .attack = 0.004f},
      {.hertz = 280.0f, .level = -9.0f, .decay = 0.02f, .attack = 0.003f},
  }};
  AddBurst(mix, noise, down - 0.02f, kGround);
  Saturate(mix, 1.2f);
  Normalize(mix, 0.95f);
  FadeOut(mix);
  return mix;
}

}  // namespace nanommo
