#include "client/sound/swings.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "client/sound/matter.h"

namespace nanommo {

namespace {

struct Shape {
  /// Near and far end of the moving section, in meters from the shoulder.
  float from;
  float to;
  /// Thickness across the flow at both ends, in meters.
  float thick_from;
  float thick_to;
  /// Peak speed of the far end, m/s.
  float speed;
  /// Half width of the speed curve at half maximum, in seconds.
  float width;
};

// Indexed by Arm.
constexpr std::array<Shape, kArms.size()> kShapes = {{
    {.from = 0.8f,
     .to = 1.55f,
     .thick_from = 0.006f,
     .thick_to = 0.0035f,
     .speed = 24.0f,
     .width = 0.05f},
    {.from = 0.9f,
     .to = 2.1f,
     .thick_from = 0.009f,
     .thick_to = 0.005f,
     .speed = 24.0f,
     .width = 0.068f},
    {.from = 0.9f,
     .to = 2.4f,
     .thick_from = 0.02f,
     .thick_to = 0.006f,
     .speed = 22.0f,
     .width = 0.042f},
    {.from = 0.8f,
     .to = 1.6f,
     .thick_from = 0.022f,
     .thick_to = 0.009f,
     .speed = 21.0f,
     .width = 0.06f},
    {.from = 0.8f,
     .to = 1.6f,
     .thick_from = 0.02f,
     .thick_to = 0.026f,
     .speed = 19.0f,
     .width = 0.07f},
    {.from = 0.8f,
     .to = 1.9f,
     .thick_from = 0.02f,
     .thick_to = 0.014f,
     .speed = 21.0f,
     .width = 0.055f},
    {.from = 0.2f,
     .to = 0.75f,
     .thick_from = 0.03f,
     .thick_to = 0.024f,
     .speed = 11.0f,
     .width = 0.045f},
}};

// Strouhal number of a rod. Vortex shedding at 0.2 v / d.
constexpr float kStrouhal = 0.2f;

}  // namespace

// One Aeolian tone per section of the weapon, after the sword model of
// Selfridge, Reiss and Avital. The dipole amplitude is proportional to v^3.
Samples Swing(Arm arm, uint32_t seed) {
  const Shape& shape = kShapes[static_cast<std::size_t>(arm)];
  Noise noise(seed);
  const float top = shape.speed * noise.Between(0.94f, 1.06f);
  constexpr int kStretches = 7;
  constexpr float kAfter = 0.17f;
  Samples air(SamplesIn(kSwingPeak + kAfter));
  // Normalized speed, a bell curve that is steeper after the peak.
  const auto speed_at = [&](std::size_t i) {
    const float t = static_cast<float>(i) / kRate - kSwingPeak;
    const float off = t / (t < 0.0f ? shape.width : 0.85f * shape.width);
    return std::exp(-0.6931f * off * off);
  };
  for (int stretch = 0; stretch < kStretches; ++stretch) {
    const float share = (static_cast<float>(stretch) + 0.5f) / kStretches;
    const float radius = std::lerp(shape.from, shape.to, share);
    const float thick = std::lerp(shape.thick_from, shape.thick_to, share);
    const float fastest = top * radius / shape.to;
    Filter lift;
    Filter drag;
    // Turbulence widens the tone.
    const float q = noise.Between(1.8f, 3.2f);
    float waver = 0.0f;
    float hertz = 0.0f;
    float level = 0.0f;
    for (std::size_t i = 0; i < air.size(); ++i) {
      if (i % 16 == 0) {
        const float speed = fastest * speed_at(i);
        waver += 0.08f * (noise.Next() - waver);
        hertz =
            std::max(kStrouhal * speed / thick * (1.0f + 0.5f * waver), 60.0f);
        level = std::pow(speed / 20.0f, 3.0f) * std::sqrt(thick / 0.006f);
      }
      const float in = noise.Next();
      // Lift oscillates at the shedding frequency, drag at twice that.
      air[i] += level * (lift.Run(in, hertz, q).band / q +
                         0.3f * drag.Run(in, 2.0f * hertz, q).band / q);
    }
  }
  // Broadband noise of the turbulent boundary layer.
  Filter hiss;
  const float up = Level(-9.0f);
  const float floor = Peak(air);
  for (std::size_t i = 0; i < air.size(); ++i) {
    const float speed = speed_at(i);
    air[i] += up * floor * speed * speed * speed * speed *
              hiss.Run(noise.Next(), 3800.0f, 0.5f).band;
  }
  FadeOut(air);
  Normalize(air, 0.5f);
  return air;
}

// Octaves at one level from 2.5 to 10 kHz, over a floor that is 13 dB lower.
Samples RushOfAir(uint32_t seed) {
  constexpr float kLasts = 0.23f;
  constexpr std::array<Band, 6> kBands = {{
      {.hertz = 250.0f, .level = -12.0f, .decay = 0.1f, .attack = kRushPeak},
      {.hertz = 700.0f, .level = -10.5f, .decay = 0.1f, .attack = kRushPeak},
      {.hertz = 2700.0f, .level = -3.0f, .decay = 0.11f, .attack = kRushPeak},
      {.hertz = 4200.0f, .level = 0.0f, .decay = 0.1f, .attack = kRushPeak},
      {.hertz = 6500.0f, .level = 0.0f, .decay = 0.095f, .attack = kRushPeak},
      {.hertz = 9500.0f, .level = 0.0f, .decay = 0.085f, .attack = kRushPeak},
  }};
  Noise noise(seed);
  Samples air;
  AddBurst(air, noise, 0.0f, kBands);
  air.resize(SamplesIn(kLasts));
  const float tail = static_cast<float>(SamplesIn(0.035f));
  for (std::size_t i = 0; i < air.size(); ++i) {
    const float left = static_cast<float>(air.size() - i) / tail;
    air[i] *= std::min(left, 1.0f);
  }
  Normalize(air, 0.5f);
  return air;
}

}  // namespace nanommo
