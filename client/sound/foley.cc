#include "client/sound/foley.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <utility>

#include "client/scenery/ground.h"
#include "client/sound/layers.h"
#include "common/content/world.h"
#include "common/terrain/storeys.h"

namespace nanommo {

namespace {

constexpr float kStepPeak = 0.6f;

}  // namespace

// The world file's grounds are the client's, in one order.
static_assert(static_cast<int>(world::GROUND_GRASS) ==
              static_cast<int>(Ground::kGrass));
static_assert(static_cast<int>(world::GROUND_SAND) ==
              static_cast<int>(Ground::kSand));
static_assert(static_cast<int>(world::GROUND_ROCK) ==
              static_cast<int>(Ground::kRock));
static_assert(static_cast<int>(world::GROUND_SNOW) ==
              static_cast<int>(Ground::kSnow));
static_assert(static_cast<int>(world::GROUND_ASH) ==
              static_cast<int>(Ground::kAsh));
static_assert(static_cast<int>(world::GROUND_STONE) ==
              static_cast<int>(Ground::kStone));
static_assert(static_cast<int>(world::GROUND_WATER) ==
              static_cast<int>(Ground::kWater));
static_assert(static_cast<int>(world::GROUND_WOOD) ==
              static_cast<int>(Ground::kWood));

LandSound SoundOf(int land) {
  const world::Biome& biome = BiomeOf(land);
  const world::Underfoot& underfoot = biome.underfoot();
  LandSound sound = {.sand = static_cast<Ground>(underfoot.sand()),
                     .grass = static_cast<Ground>(underfoot.grass()),
                     .rock = static_cast<Ground>(underfoot.rock()),
                     .snow = static_cast<Ground>(underfoot.snow()),
                     .chord = {}};
  for (int note = 0; note < 3 && note < biome.chord_size(); ++note) {
    sound.chord[static_cast<std::size_t>(note)] = biome.chord(note);
  }
  return sound;
}

Ground GroundAt(const Terrain& terrain, int land, Position at) {
  const float x = at.x.metres();
  const float z = at.z.metres();
  const bool at_a_bridge = std::ranges::any_of(
      terrain.bridges(),
      [x, z](const Bridge& bridge) { return bridge.Away(x, z, 0.0f) < 0.2f; });
  if (at_a_bridge && at.storey == Bridge::kStorey) {
    return Ground::kWood;
  }
  if (at.storey == HouseRoom::kStorey && terrain.RoomWith(x, z) >= 0) {
    return Ground::kWood;
  }
  if (terrain.OnSkyIsland(at)) {
    const LandSound sound = SoundOf(land);
    return BiomeOf(land).has_winter() ? sound.snow : sound.grass;
  }
  if (!at_a_bridge &&
      (at.storey != 0 ||
       (terrain.storeys() != nullptr &&
        terrain.storeys()->Top(x, z, terrain.Height(at)).has_value()))) {
    return Ground::kStone;
  }
  const float height = terrain.Height(x, z);
  if (height < Terrain::kSeaLevel) {
    return Ground::kWater;
  }
  // In meters either way, for the slope.
  constexpr float kStep = 0.5f;
  const float dx = terrain.Height(x + kStep, z) - terrain.Height(x - kStep, z);
  const float dz = terrain.Height(x, z + kStep) - terrain.Height(x, z - kStep);
  const float up =
      2.0f * kStep / std::sqrt(dx * dx + dz * dz + 4.0f * kStep * kStep);
  const LandSound sound = SoundOf(land);
  switch (SurfaceAt(height, up, BeltsOf(land))) {
    case Surface::kSand:
      return sound.sand;
    case Surface::kGrass:
      return sound.grass;
    case Surface::kRock:
      return sound.rock;
    case Surface::kSnow:
      return sound.snow;
  }
  return sound.grass;
}

Samples Step(Ground ground, uint32_t seed) {
  Noise noise(seed);
  const float toe = noise.Between(0.04f, 0.07f);
  Samples step;
  switch (ground) {
    case Ground::kGrass:
      Mix(step,
          Hiss(noise, 0.15f, noise.Between(250.0f, 400.0f), 0.7f, Pass::kLow,
               0.002f, 0.03f),
          0.0f, 1.0f);
      Mix(step,
          Hiss(noise, 0.2f, noise.Between(2000.0f, 3500.0f), 1.0f, Pass::kBand,
               0.015f, 0.05f),
          0.0f, 0.2f);
      Mix(step,
          Crackle(noise, 0.15f, 300.0f, noise.Between(2000.0f, 3000.0f), 1.5f,
                  0.01f, 0.04f),
          0.0f, 0.4f);
      Mix(step,
          Hiss(noise, 0.12f, noise.Between(300.0f, 500.0f), 0.7f, Pass::kLow,
               0.004f, 0.025f),
          toe, 0.6f);
      break;
    case Ground::kSand:
      Mix(step,
          Hiss(noise, 0.15f, noise.Between(150.0f, 250.0f), 0.7f, Pass::kLow,
               0.004f, 0.04f),
          0.0f, 1.0f);
      Mix(step,
          Crackle(noise, 0.3f, 3000.0f, noise.Between(3000.0f, 4500.0f), 0.8f,
                  0.01f, 0.07f),
          0.0f, 0.4f);
      Mix(step,
          Crackle(noise, 0.2f, 2000.0f, noise.Between(3000.0f, 4500.0f), 0.8f,
                  0.005f, 0.04f),
          toe, 0.3f);
      break;
    case Ground::kSnow:
      Mix(step,
          Hiss(noise, 0.15f, noise.Between(120.0f, 180.0f), 0.7f, Pass::kLow,
               0.006f, 0.04f),
          0.0f, 0.8f);
      Mix(step,
          Crackle(noise, 0.35f, 1500.0f, noise.Between(1500.0f, 2200.0f), 1.5f,
                  0.02f, 0.08f),
          0.0f, 0.6f);
      Mix(step,
          Crackle(noise, 0.25f, 1200.0f, noise.Between(1800.0f, 2600.0f), 1.5f,
                  0.01f, 0.05f),
          toe, 0.4f);
      break;
    case Ground::kAsh:
      Mix(step,
          Hiss(noise, 0.15f, noise.Between(160.0f, 220.0f), 0.7f, Pass::kLow,
               0.003f, 0.05f),
          0.0f, 1.0f);
      Mix(step,
          Crackle(noise, 0.3f, 600.0f, noise.Between(2400.0f, 3200.0f), 4.0f,
                  0.005f, 0.06f),
          0.0f, 0.5f);
      Mix(step,
          Crackle(noise, 0.2f, 500.0f, noise.Between(2800.0f, 3600.0f), 4.0f,
                  0.005f, 0.04f),
          toe, 0.35f);
      break;
    case Ground::kRock:
      Mix(step, Click(noise, 4500.0f), 0.0f, 0.4f);
      Mix(step,
          Hiss(noise, 0.1f, noise.Between(1000.0f, 1400.0f), 3.0f, Pass::kBand,
               0.001f, 0.015f),
          0.0f, 1.0f);
      Mix(step,
          Crackle(noise, 0.12f, 250.0f, noise.Between(2000.0f, 3000.0f), 6.0f,
                  0.005f, 0.04f),
          0.01f, 0.5f);
      Mix(step,
          Hiss(noise, 0.1f, noise.Between(1100.0f, 1500.0f), 3.0f, Pass::kBand,
               0.001f, 0.012f),
          toe, 0.6f);
      break;
    case Ground::kStone:
      Mix(step, Click(noise, 4000.0f), 0.0f, 0.3f);
      Mix(step,
          Hiss(noise, 0.2f, noise.Between(600.0f, 800.0f), 8.0f, Pass::kBand,
               0.001f, 0.04f),
          0.0f, 1.0f);
      Mix(step,
          Hiss(noise, 0.2f, noise.Between(650.0f, 850.0f), 8.0f, Pass::kBand,
               0.001f, 0.03f),
          toe, 0.6f);
      Echo(step, 0.06f, 0.35f);
      Echo(step, 0.13f, 0.15f);
      break;
    case Ground::kWood: {
      // The board gives way under the heel, and the hollow under it answers.
      const float board = noise.Between(150.0f, 200.0f);
      Mix(step,
          Hiss(noise, 0.05f, noise.Between(700.0f, 1000.0f), 1.2f, Pass::kLow,
               0.001f, 0.012f),
          0.0f, 0.9f);
      Mix(step, Tone(0.22f, board * 1.12f, board, 0.002f, 0.045f), 0.0f, 0.9f);
      Mix(step, Tone(0.14f, board * 2.7f, board * 2.6f, 0.001f, 0.022f), 0.0f,
          0.32f);
      Mix(step,
          Hiss(noise, 0.22f, board * 1.6f, 6.0f, Pass::kBand, 0.003f, 0.06f),
          0.004f, 0.7f);
      Mix(step,
          Hiss(noise, 0.12f, noise.Between(900.0f, 1300.0f), 2.0f, Pass::kBand,
               0.001f, 0.012f),
          toe, 0.35f);
      Mix(step, Tone(0.12f, board * 1.3f, board * 1.22f, 0.002f, 0.03f), toe,
          0.4f);
      if (noise.Between(0.0f, 1.0f) < 0.3f) {
        Mix(step,
            Crackle(noise, 0.16f, 160.0f, noise.Between(700.0f, 1100.0f), 12.0f,
                    0.02f, 0.05f),
            toe, 0.22f);
      }
      break;
    }
    case Ground::kWater:
      Mix(step,
          Hiss(noise, 0.3f, noise.Between(1200.0f, 2000.0f), 0.6f, Pass::kBand,
               0.005f, 0.06f),
          0.0f, 0.7f);
      Mix(step, Hiss(noise, 0.3f, 400.0f, 0.7f, Pass::kLow, 0.02f, 0.08f), 0.0f,
          0.8f);
      for (int bubble = 0, n = static_cast<int>(noise.Between(3.0f, 7.0f));
           bubble < n; ++bubble) {
        const float hertz = noise.Between(500.0f, 1300.0f);
        Mix(step, Tone(0.08f, hertz, hertz * 1.6f, 0.002f, 0.02f),
            noise.Between(0.01f, 0.18f), 0.3f);
      }
      break;
  }
  Normalize(step, kStepPeak);
  return step;
}

Samples Slide(bool drawn, uint32_t seed) {
  Noise noise(seed);
  const float leather = noise.Between(500.0f, 750.0f);
  Samples slide;
  if (drawn) {
    Mix(slide, Whoosh(noise, 0.2f, leather, 3.0f * leather, 0.6f), 0.0f, 0.8f);
    Mix(slide,
        Hiss(noise, 0.25f, noise.Between(3800.0f, 5000.0f), 5.0f, Pass::kBand,
             0.05f, 0.06f),
        0.02f, 0.3f);
  } else {
    Mix(slide, Whoosh(noise, 0.24f, 2.0f * leather, leather, 0.4f), 0.0f, 0.7f);
    Mix(slide,
        Hiss(noise, 0.12f, noise.Between(180.0f, 260.0f), 0.7f, Pass::kLow,
             0.003f, 0.03f),
        0.13f, 0.8f);
    Mix(slide, Click(noise, 2400.0f), 0.13f, 0.2f);
  }
  Mix(slide, Crackle(noise, 0.2f, 180.0f, leather, 3.0f, 0.03f, 0.06f), 0.0f,
      0.4f);
  FadeOut(slide);
  Normalize(slide, kStepPeak);
  return slide;
}

Samples Departure(uint32_t seed) {
  Noise noise(seed);
  constexpr float kLength = 1.0f;
  Samples sound(SamplesIn(kLength));
  std::array<Oscillator, 3> voices;
  Filter filter;
  float wobble = 0.0f;
  for (std::size_t i = 0; i < sound.size(); ++i) {
    const float t = Seconds(i) / kLength;
    const float hertz = 160.0f * std::exp2(2.0f * t);
    wobble += (4.0f + 14.0f * t) / kRate;
    const float tremolo =
        0.7f + 0.3f * std::sin(2.0f * std::numbers::pi_v<float> * wobble);
    const float tone = voices[0].Next(hertz) + voices[1].Next(hertz * 1.007f) +
                       0.5f * voices[2].Next(hertz * 1.5f);
    const float air =
        filter.Run(noise.Next(), 300.0f * std::exp2(4.0f * t), 1.5f).band /
        1.5f;
    const float rise = t * t;
    const float fall = t > 0.85f ? std::exp(-(t - 0.85f) / 0.05f) : 1.0f;
    sound[i] = (0.25f * tone * tremolo + 0.6f * air) * rise * fall;
  }
  FadeOut(sound);
  Normalize(sound, 0.55f);
  return sound;
}

Samples PickUp(bool gold, uint32_t seed) {
  Noise noise(seed);
  const float cloth = noise.Between(700.0f, 950.0f);
  Samples taken;
  Mix(taken, Whoosh(noise, 0.12f, cloth, 2.2f * cloth, 0.5f), 0.0f, 0.45f);
  constexpr float kInTheBag = 0.09f;
  Mix(taken,
      Hiss(noise, 0.12f, noise.Between(240.0f, 320.0f), 0.8f, Pass::kLow,
           0.002f, 0.025f),
      kInTheBag, 0.9f);
  Mix(taken, Crackle(noise, 0.1f, 220.0f, 1.6f * cloth, 2.0f, 0.004f, 0.03f),
      kInTheBag, 0.3f);
  if (gold) {
    // Partials of a free disc.
    constexpr std::array<float, 3> kDisc = {1.0f, 1.73f, 2.33f};
    for (int coin = 0; coin < 4; ++coin) {
      const float hertz = noise.Between(3000.0f, 3900.0f);
      const float at = kInTheBag + 0.045f * static_cast<float>(coin) +
                       noise.Between(0.0f, 0.02f);
      for (const float partial : kDisc) {
        Mix(taken,
            Tone(0.22f, partial * hertz, partial * hertz, 0.001f,
                 0.05f / partial),
            at, 0.22f / partial);
      }
    }
  }
  FadeOut(taken);
  Normalize(taken, 0.4f);
  return taken;
}

Samples Mention() {
  Samples mention;
  // A, then the E above it.
  constexpr float kFirst = 880.0f;
  constexpr float kSecond = kFirst * 1.5f;
  constexpr float kApart = 0.11f;
  for (const auto& [hertz, at] :
       {std::pair{kFirst, 0.0f}, std::pair{kSecond, kApart}}) {
    Mix(mention, Tone(0.6f, hertz, hertz, 0.004f, 0.25f), at, 1.0f);
    Mix(mention, Tone(0.4f, 2.0f * hertz, 2.0f * hertz, 0.002f, 0.12f), at,
        0.25f);
  }
  Normalize(mention, 0.35f);
  return mention;
}

Samples Arrival(int land) {
  const LandSound sound = SoundOf(land);
  Noise noise(static_cast<uint32_t>(land));
  // In seconds, when we land.
  constexpr float kLand = 0.4f;
  Samples arrival;
  Mix(arrival, Whoosh(noise, kLand + 0.15f, 300.0f, 3500.0f, 0.75f), 0.0f,
      1.2f);
  Mix(arrival, Tone(1.0f, 95.0f, 36.0f, 0.004f, 0.25f), kLand, 1.6f);
  Mix(arrival, Hiss(noise, 1.2f, 180.0f, 0.7f, Pass::kLow, 0.005f, 0.35f),
      kLand, 1.4f);
  // The root and its fifth, without a third to make it happy or sad.
  const float root = sound.chord[0] / 4.0f;
  for (const float hertz : {root, root * 1.5f, root * 2.0f}) {
    Mix(arrival, Tone(2.5f, hertz, hertz, 0.06f, 0.8f), kLand, 0.4f);
    Mix(arrival, Tone(2.5f, hertz * 1.006f, hertz * 1.006f, 0.06f, 0.8f), kLand,
        0.4f);
  }
  Mix(arrival, Whoosh(noise, 1.2f, 2500.0f, 250.0f, 0.1f), kLand, 0.6f);
  Echo(arrival, 0.23f, 0.3f);
  Normalize(arrival, 0.6f);
  return arrival;
}

}  // namespace nanommo
