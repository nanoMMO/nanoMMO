#include "client/sound/loops.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <future>  // NOLINT(build/c++11)
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "client/sound/synth.h"
#include "client/sound/takes.h"

namespace nanommo {
namespace {

constexpr float kTau = 6.2831853f;

// Meters.
constexpr float kFull = 5.0f;
constexpr float kSilent = 30.0f;

// Seconds. A loop farther from its source's position moves there. A frame and a
// buffer of the stream are shorter.
constexpr float kApart = 0.15f;

// Time constants of the volume, in seconds.
constexpr float kGlide = 0.12f;
constexpr float kQuick = 0.012f;

constexpr float kLoop = 8.0f;
constexpr float kSeam = 0.5f;

// Of a loop with a peak of 0.8.
constexpr float kVolume = 0.5f;

}  // namespace

float Carries(float away) {
  // The exponent puts 0.5 at 12 m.
  constexpr float kFall = 2.11f;
  const float near =
      std::clamp((kSilent - away) / (kSilent - kFull), 0.0f, 1.0f);
  return std::pow(near, kFall);
}

Samples FountainSound(uint32_t seed) {
  Noise noise(seed);
  const auto length = static_cast<std::size_t>(SamplesIn(kLoop));
  const auto seam = static_cast<std::size_t>(SamplesIn(kSeam));
  Samples s(length + seam, 0.0f);
  // Sheets of water hiss, louder and softer with the wind.
  Filter sheet;
  Filter body;
  for (std::size_t i = 0; i < s.size(); ++i) {
    const float t = static_cast<float>(i) / kRate;
    const float swell = 0.8f + 0.12f * std::sin(kTau * 3.0f * t / kLoop) +
                        0.08f * std::sin(kTau * 7.0f * t / kLoop + 1.3f);
    s[i] = swell * (0.1f * sheet.Run(noise.Next(), 2300.0f, 0.6f).band +
                    0.16f * body.Run(noise.Next(), 520.0f, 0.7f).band);
  }
  // Bubbles ring as they close, lower for larger ones, with a rising pitch.
  const int bubbles = static_cast<int>(230.0f * (kLoop + kSeam));
  for (int k = 0; k < bubbles; ++k) {
    const auto start = static_cast<std::size_t>(noise.Uniform() * s.size());
    const float size = noise.Uniform();
    const float hertz = 420.0f + 1900.0f * (1.0f - size) * (1.0f - size);
    const float decay = 0.006f + 0.02f * size;
    const float loud = noise.Uniform();
    const float gain = 0.12f * loud * loud;
    float phase = 0.0f;
    const auto lasts = static_cast<std::size_t>(SamplesIn(5.0f * decay));
    for (std::size_t i = 0; i < lasts && start + i < s.size(); ++i) {
      const float t = static_cast<float>(i) / kRate;
      phase += hertz * (1.0f + 0.45f * std::min(t / decay, 1.0f)) / kRate;
      s[start + i] += gain * std::min(t / 0.001f, 1.0f) * std::exp(-t / decay) *
                      std::sin(kTau * phase);
    }
  }
  for (std::size_t i = 0; i < seam; ++i) {
    const float in = static_cast<float>(i) / static_cast<float>(seam);
    s[i] = s[i] * std::sqrt(in) + s[length + i] * std::sqrt(1.0f - in);
  }
  s.resize(length);
  Normalize(s, 0.8f);
  return s;
}

Loops::Loops(uint32_t seed) { Use("fountain", FountainSound(seed)); }

Loops::~Loops() { stop_ = true; }

void Loops::Use(const std::string& name, const Samples& samples) {
  Use(name, Pack({.left = samples}));
}

void Loops::Use(const std::string& name, Take take) {
  voices_.erase(name);
  loops_[name] = std::move(take);
}

void Loops::Make(const std::string& name, Synth synth) {
  made_[name] =
      std::async(std::launch::async, [this, synth = std::move(synth)] {
        return Pack({.left = synth(stop_)});
      });
}

void Loops::Hear(std::span<const HeardLoop> heard) {
  for (auto& [name, voice] : voices_) {
    voice.volume = 0.0f;
  }
  std::erase_if(made_, [this](auto& made) {
    auto& [name, take] = made;
    const bool ready =
        take.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
    if (ready) {
      Use(name, take.get());
    }
    return ready;
  });
  for (const HeardLoop& loop : heard) {
    const auto found = loops_.find(loop.name);
    if (found == loops_.end() || found->second->frames() == 0) {
      continue;
    }
    const std::size_t frames = found->second->frames();
    Voice& voice = voices_[loop.name];
    // The nearest of several sources of a loop.
    const float volume = kVolume * Carries(loop.away);
    if (volume < voice.volume) {
      continue;
    }
    const double length = static_cast<double>(frames) / kRate;
    const double seconds =
        loop.seconds - length * std::floor(loop.seconds / length);
    voice.wanted =
        std::min(static_cast<std::size_t>(seconds * kRate), frames - 1);
    voice.volume = volume;
    voice.pan = loop.pan;
    if (!voice.started) {
      voice.at = voice.wanted;
      voice.started = true;
    }
  }
}

void Loops::Fill(std::span<float> left, std::span<float> right) {
  constexpr float kScale = 1.0f / 32767.0f;
  const std::size_t frames = std::min(left.size(), right.size());
  for (auto& [name, voice] : voices_) {
    const std::vector<int16_t>& samples = loops_[name]->samples;
    const std::size_t length = samples.size();
    if (voice.volume <= 0.0f && std::max(voice.left, voice.right) < 1e-4f) {
      voice.started = false;
      voice.left = voice.right = 0.0f;
      continue;
    }
    if (voice.volume > 0.0f) {
      const std::size_t ahead = (voice.at + length - voice.wanted) % length;
      voice.moves =
          static_cast<float>(std::min(ahead, length - ahead)) > kApart * kRate;
    }
    for (std::size_t i = 0; i < frames; ++i) {
      if (voice.moves && std::max(voice.left, voice.right) < 1e-3f) {
        voice.at = (voice.wanted + i) % length;
        voice.moves = false;
      }
      const float volume = voice.moves ? 0.0f : voice.volume;
      const float glide = 1.0f / ((voice.moves ? kQuick : kGlide) * kRate);
      voice.left +=
          (volume * std::min(1.0f, 1.0f - voice.pan) - voice.left) * glide;
      voice.right +=
          (volume * std::min(1.0f, 1.0f + voice.pan) - voice.right) * glide;
      const float sample = static_cast<float>(samples[voice.at]) * kScale;
      left[i] += voice.left * sample;
      right[i] += voice.right * sample;
      voice.at = (voice.at + 1) % length;
    }
  }
}

}  // namespace nanommo
