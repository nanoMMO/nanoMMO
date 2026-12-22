#include "client/sound/synth.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <numeric>
#include <vector>

namespace nanommo {

// MurmurHash3's last steps, which start seeds next to each other far apart.
Noise::Noise(uint32_t seed) : state_(seed + 0x9E3779B9u) {
  state_ ^= state_ >> 16;
  state_ *= 0x85EBCA6Bu;
  state_ ^= state_ >> 13;
  state_ *= 0xC2B2AE35u;
  state_ ^= state_ >> 16;
}

float Noise::Uniform() {
  // A linear congruential generator, whose top bits are the random ones.
  state_ = state_ * 1664525u + 1013904223u;
  return static_cast<float>(state_ >> 8) / 16777216.0f;
}

float Noise::Between(float low, float high) {
  return low + (high - low) * Uniform();
}

// Andrew Simper's, which stays steady however fast the frequency moves.
Filter::Out Filter::Run(float in, float hertz, float q) {
  // std::tan takes longer than the rest, and most sounds stay at one frequency.
  if (hertz != hertz_) {
    hertz_ = hertz;
    // A little under half the rate, the highest it can carry.
    const float limited = std::clamp(hertz, 20.0f, 0.45f * kRate);
    g_ = std::tan(std::numbers::pi_v<float> * limited / kRate);
  }
  const float g = g_;
  const float k = 1.0f / q;
  const float a1 = 1.0f / (1.0f + g * (g + k));
  const float a2 = g * a1;
  const float a3 = g * a2;
  const float v3 = in - sum2_;
  const float band = a1 * sum1_ + a2 * v3;
  const float low = sum2_ + a2 * sum1_ + a3 * v3;
  sum1_ = 2.0f * band - sum1_;
  sum2_ = 2.0f * low - sum2_;
  return {.low = low, .band = band, .high = in - k * band - low};
}

float Oscillator::Next(float hertz) {
  const float sample = std::sin(2.0f * std::numbers::pi_v<float> * phase_);
  phase_ += hertz / kRate;
  phase_ -= std::floor(phase_);
  return sample;
}

float Envelope(float t, float attack, float decay) {
  if (t < 0.0f) {
    return 0.0f;
  }
  if (t < attack) {
    return t / attack;
  }
  return std::exp(-(t - attack) / decay);
}

int SamplesIn(float seconds) {
  return static_cast<int>(std::lround(std::max(seconds, 0.0f) * kRate));
}

void Mix(Samples& mix, const Samples& sound, float at, float gain) {
  const std::size_t start = SamplesIn(at);
  if (mix.size() < start + sound.size()) {
    mix.resize(start + sound.size(), 0.0f);
  }
  for (std::size_t i = 0; i < sound.size(); ++i) {
    mix[start + i] += gain * sound[i];
  }
}

float Peak(const Samples& samples) {
  float peak = 0.0f;
  for (const float sample : samples) {
    peak = std::max(peak, std::abs(sample));
  }
  return peak;
}

void Normalize(Samples& samples, float peak) {
  const float loudest = Peak(samples);
  if (loudest == 0.0f) {
    return;
  }
  for (float& sample : samples) {
    sample *= peak / loudest;
  }
}

// The measure of ITU-R BS.1770, with a shelf for the head and a high pass.
float Loudness(const Samples& samples) {
  // Four decibels, as the root of the amplitude.
  constexpr float kHead = 1.259f;
  constexpr int kStep = kRate / 20;
  constexpr std::size_t kSteps = 8;
  Filter head;
  Filter rumble;
  std::vector<double> steps(samples.size() / kStep + 1, 0.0);
  for (std::size_t i = 0; i < samples.size(); ++i) {
    constexpr float kQ = 0.707f;
    const Filter::Out out = head.Run(samples[i], 1887.0f, kQ);
    const float lifted = kHead * kHead * samples[i] +
                         (1.0f - kHead) * kHead / kQ * out.band +
                         (1.0f - kHead * kHead) * out.low;
    const float heard = rumble.Run(lifted, 38.0f, 0.5f).high;
    steps[i / kStep] += static_cast<double>(heard) * heard;
  }
  double loudest = 0.0;
  for (std::size_t from = 0; from < steps.size(); ++from) {
    const std::size_t to = std::min(from + kSteps, steps.size());
    loudest = std::max(loudest, std::accumulate(steps.begin() + from,
                                                steps.begin() + to, 0.0));
  }
  const double mean = 2.0 * loudest / (kStep * kSteps);
  return static_cast<float>(-0.691 + 10.0 * std::log10(mean + 1e-12));
}

void FadeOut(Samples& samples) {
  const std::size_t fade =
      std::min<std::size_t>(SamplesIn(0.01f), samples.size());
  for (std::size_t i = 0; i < fade; ++i) {
    samples[samples.size() - 1 - i] *= static_cast<float>(i) / fade;
  }
}

void Limit(Samples& samples) {
  for (float& sample : samples) {
    sample = std::tanh(sample);
  }
}

}  // namespace nanommo
