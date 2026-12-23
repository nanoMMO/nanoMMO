#include "client/sound/matter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <vector>

namespace nanommo {

namespace {

constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;

// Time constants per 60 dB of decay.
constexpr float kSilent = 6.9f;

void Fit(Samples& mix, std::size_t length) {
  if (mix.size() < length) {
    mix.resize(length, 0.0f);
  }
}

float LogBetween(Noise& noise, float low, float high) {
  return low * std::pow(high / low, noise.Uniform());
}

}  // namespace

float Level(float decibels) { return std::pow(10.0f, decibels / 20.0f); }

void AddBurst(Samples& mix, Noise& noise, float at, std::span<const Band> bands,
              float gain) {
  const auto start = static_cast<std::size_t>(SamplesIn(at));
  for (const Band& band : bands) {
    const auto length =
        static_cast<std::size_t>(SamplesIn(band.attack + kSilent * band.decay));
    Fit(mix, start + length);
    // Two in series for skirts of 12 dB per octave.
    Filter first;
    Filter second;
    constexpr float kQ = 1.1f;
    // Normalizes the band power by its width.
    const float level =
        gain * Level(band.level) * 2.2f / std::sqrt(band.hertz / 1000.0f);
    const float fall = std::exp(-1.0f / (band.decay * kRate));
    const float rise = 1.0f / std::max(band.attack * kRate, 1.0f);
    float up = 0.0f;
    float down = 1.0f;
    for (std::size_t i = 0; i < length; ++i) {
      if (up < 1.0f) {
        up = std::min(up + rise, 1.0f);
      } else {
        down *= fall;
      }
      const float in = noise.Next();
      const float once = first.Run(in, band.hertz, kQ).band / kQ;
      mix[start + i] +=
          level * up * down * second.Run(once, band.hertz, kQ).band / kQ;
    }
  }
}

void Roughen(Samples& samples, Noise& noise, float rate, float least) {
  float level = 1.0f;
  float toward = 1.0f;
  int next = 0;
  const float follow = 1.0f - std::exp(-2.0f * rate / kRate);
  for (float& sample : samples) {
    if (--next <= 0) {
      next = std::max(SamplesIn(noise.Between(0.4f, 1.6f) / rate), 1);
      toward = noise.Between(least, 1.0f);
    }
    level += follow * (toward - level);
    sample *= level;
  }
}

void AddGrains(Samples& mix, Noise& noise, float at, const Grains& grains,
               float gain) {
  for (int i = 0; i < grains.count; ++i) {
    const float after =
        -0.5f * grains.over *
        std::log(std::max(noise.Uniform() * noise.Uniform(), 1e-6f));
    const float hertz = LogBetween(noise, grains.low, grains.high);
    const float decay = grains.periods / hertz;
    // Late grains are attenuated, since a loud one in the tail is heard as a
    // tick.
    const float level = gain * std::pow(noise.Uniform(), grains.skew) *
                        std::exp(-0.7f * after / grains.over);
    const auto start = static_cast<std::size_t>(SamplesIn(at + after));
    const auto length = static_cast<std::size_t>(SamplesIn(5.0f * decay));
    Fit(mix, start + length);
    const float fall = std::exp(-1.0f / (decay * kRate));
    float phase = noise.Uniform();
    const float step = hertz / kRate;
    float loud = level;
    for (std::size_t s = 0; s < length; ++s) {
      mix[start + s] += loud * std::sin(kTwoPi * phase);
      phase += step;
      phase -= std::floor(phase);
      loud *= fall;
    }
  }
}

void AddModes(Samples& mix, float at, const Samples& force,
              std::span<const Mode> modes, float gain) {
  // SIMD width.
  constexpr std::size_t kLanes = 8;
  const auto start = static_cast<std::size_t>(SamplesIn(at));
  while (!modes.empty()) {
    const std::span<const Mode> some =
        modes.first(std::min(kLanes, modes.size()));
    modes = modes.subspan(some.size());
    std::array<float, kLanes> last{};
    std::array<float, kLanes> before{};
    std::array<float, kLanes> by_last{};
    std::array<float, kLanes> by_before{};
    std::array<float, kLanes> drive{};
    float longest = 0.0f;
    for (std::size_t m = 0; m < some.size(); ++m) {
      const float radius = std::exp(-1.0f / (some[m].decay * kRate));
      const float turn = kTwoPi * some[m].hertz / kRate;
      by_last[m] = 2.0f * radius * std::cos(turn);
      by_before[m] = -radius * radius;
      // Unit impulse, unit amplitude.
      drive[m] = gain * some[m].gain * std::sin(turn);
      longest = std::max(longest, some[m].decay);
    }
    const std::size_t length =
        force.size() + static_cast<std::size_t>(SamplesIn(kSilent * longest));
    Fit(mix, start + length);
    for (std::size_t i = 0; i < length; ++i) {
      const float in = i < force.size() ? force[i] : 0.0f;
      float sum = 0.0f;
      for (std::size_t m = 0; m < kLanes; ++m) {
        const float now =
            drive[m] * in + by_last[m] * last[m] + by_before[m] * before[m];
        before[m] = last[m];
        last[m] = now;
        sum += now;
      }
      mix[start + i] += sum;
    }
  }
}

Samples ContactPulses(Noise& noise, float width, int hits, float over) {
  Samples force;
  for (int i = 0; i < hits; ++i) {
    const float share =
        i == 0 ? 0.0f : (static_cast<float>(i) - noise.Uniform()) / hits;
    const float strength =
        i == 0 ? 1.0f : noise.Between(0.15f, 0.8f) * (1.0f - 0.8f * share);
    const float wide = width * noise.Between(0.8f, 1.25f);
    const auto start = static_cast<std::size_t>(SamplesIn(over * share));
    const auto length =
        std::max<std::size_t>(static_cast<std::size_t>(SamplesIn(wide)), 2);
    Fit(force, start + length);
    // Unit area, for an impulse independent of the width.
    const float height = strength * 2.0f / static_cast<float>(length);
    for (std::size_t s = 0; s < length; ++s) {
      const float t = (static_cast<float>(s) + 0.5f) / length;
      force[start + s] += height * 0.5f * (1.0f - std::cos(kTwoPi * t));
    }
  }
  return force;
}

namespace {

// Internal and radiation losses grow with frequency, over a floor from the
// mounting.
float DecayAt(float hertz, float damping) {
  const float kilohertz = hertz / 1000.0f;
  return 1.0f / (damping * (0.75f + 0.25f * kilohertz));
}

// Radiation efficiency of bending waves, which is low below the coincidence
// frequency. That is about 12 / thickness in meters for steel.
float Radiated(float hertz, float coincidence) {
  const float share = hertz / coincidence;
  return share * share / (1.0f + share * share);
}

}  // namespace

std::vector<Mode> BarModes(Noise& noise, float lowest, float highest,
                           float damping, float coincidence) {
  std::vector<Mode> modes;
  const float where = noise.Between(0.12f, 0.88f);
  const auto add = [&](float hertz, float shape) {
    // An uneven cross-section splits modes into close pairs.
    for (const float split : {1.0f, noise.Between(1.004f, 1.018f)}) {
      modes.push_back(
          {.hertz = hertz * split,
           .decay = DecayAt(hertz, damping * noise.Between(0.6f, 1.7f)),
           .gain = noise.Between(0.3f, 0.7f) * (0.15f + 0.85f * shape) *
                   Radiated(hertz, coincidence)});
    }
  };
  for (int n = 1; n < 40; ++n) {
    // Euler-Bernoulli beam with free ends, (2n + 1)^2 / 3.011^2 relative to the
    // first mode.
    const float order = n == 1 ? 3.0112f : static_cast<float>(2 * n + 1);
    const float hertz = lowest * order * order / (3.0112f * 3.0112f) *
                        noise.Between(0.985f, 1.015f);
    if (hertz > highest) {
      break;
    }
    add(hertz, std::abs(std::cos(std::numbers::pi_v<float> *
                                 (static_cast<float>(n) + 0.5f) * where)));
  }
  // Torsion modes are harmonic.
  const float twist = 5.3f * lowest;
  for (int n = 1; static_cast<float>(n) * twist < highest; ++n) {
    add(static_cast<float>(n) * twist * noise.Between(0.97f, 1.03f),
        0.6f * std::abs(std::cos(std::numbers::pi_v<float> *
                                 static_cast<float>(n) * where)));
  }
  return modes;
}

std::vector<Mode> PlateModes(Noise& noise, float lowest, float highest,
                             float ratio, float damping, float coincidence) {
  std::vector<Mode> modes;
  const float x = noise.Between(0.2f, 0.8f);
  const float y = noise.Between(0.2f, 0.8f);
  constexpr float kPi = std::numbers::pi_v<float>;
  for (int m = 1; m < 14; ++m) {
    for (int n = 1; n < 14; ++n) {
      const auto across = static_cast<float>(m * m);
      const float along = static_cast<float>(n * n) * ratio * ratio;
      // Detuned from an ideal plate, for dents and rivets.
      const float hertz = lowest * (across + along) / (1.0f + ratio * ratio) *
                          noise.Between(0.95f, 1.05f);
      if (hertz > highest) {
        break;
      }
      const float shape = std::abs(std::sin(kPi * static_cast<float>(m) * x) *
                                   std::sin(kPi * static_cast<float>(n) * y));
      modes.push_back(
          {.hertz = hertz,
           .decay = DecayAt(hertz, damping * noise.Between(0.6f, 1.6f)),
           .gain = (0.1f + 0.9f * shape) * Radiated(hertz, coincidence)});
    }
  }
  return modes;
}

std::vector<Mode> BodyModes(Noise& noise, int count, float low, float high,
                            float decay_low, float decay_high) {
  std::vector<Mode> modes;
  for (int i = 0; i < count; ++i) {
    const float share =
        (static_cast<float>(i) + noise.Between(0.1f, 0.9f)) / count;
    modes.push_back(
        {.hertz = low * std::pow(high / low, share),
         .decay = decay_low * std::pow(decay_high / decay_low, share),
         .gain = noise.Between(0.4f, 1.0f)});
  }
  return modes;
}

void AddThump(Samples& mix, float at, float from, float to, float glide,
              float decay, float gain) {
  const auto start = static_cast<std::size_t>(SamplesIn(at));
  const auto length = static_cast<std::size_t>(SamplesIn(kSilent * decay));
  Fit(mix, start + length);
  const float slow = std::exp(-1.0f / (glide * kRate));
  const float fall = std::exp(-1.0f / (decay * kRate));
  float above = from - to;
  float loud = gain;
  // Starts at a zero crossing.
  float phase = 0.0f;
  for (std::size_t i = 0; i < length; ++i) {
    mix[start + i] += loud * std::sin(kTwoPi * phase);
    phase += (to + above) / kRate;
    phase -= std::floor(phase);
    above *= slow;
    loud *= fall;
  }
}

void Saturate(Samples& samples, float drive) {
  for (float& sample : samples) {
    sample = std::tanh(drive * sample) / drive;
  }
}

}  // namespace nanommo
