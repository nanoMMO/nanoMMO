#include "client/sound/layers.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

float Take(const Filter::Out& out, Pass pass, float q) {
  switch (pass) {
    case Pass::kLow:
      return out.low;
    case Pass::kBand:
      return out.band / q;
    case Pass::kHigh:
      return out.high;
  }
  return out.low;
}

// The ratio is the same each moment, as we hear pitch.
float Glide(float from, float to, float t) {
  return from * std::pow(to / from, t);
}

}  // namespace

Samples Hiss(Noise& noise, float seconds, float hertz, float q, Pass pass,
             float attack, float decay) {
  Samples hiss(SamplesIn(seconds));
  Filter filter;
  for (std::size_t i = 0; i < hiss.size(); ++i) {
    hiss[i] = Take(filter.Run(noise.Next(), hertz, q), pass, q) *
              Envelope(Seconds(i), attack, decay);
  }
  FadeOut(hiss);
  return hiss;
}

Samples Crackle(Noise& noise, float seconds, float per_second, float hertz,
                float q, float attack, float decay) {
  Samples crackle(SamplesIn(seconds));
  Filter filter;
  for (std::size_t i = 0; i < crackle.size(); ++i) {
    const float chance =
        per_second / kRate * Envelope(Seconds(i), attack, decay);
    const float click = noise.Uniform() < chance ? noise.Next() : 0.0f;
    // An impulse rings quietly through a narrow band.
    crackle[i] = 4.0f * filter.Run(click, hertz, q).band;
  }
  FadeOut(crackle);
  return crackle;
}

Samples Click(Noise& noise, float hertz) {
  return Hiss(noise, 0.03f, hertz, 0.7f, Pass::kBand, 0.0005f, 0.004f);
}

Samples Tone(float seconds, float from, float to, float attack, float decay) {
  Samples tone(SamplesIn(seconds));
  Oscillator oscillator;
  for (std::size_t i = 0; i < tone.size(); ++i) {
    const float t = Seconds(i);
    tone[i] = oscillator.Next(Glide(from, to, t / seconds)) *
              Envelope(t, attack, decay);
  }
  FadeOut(tone);
  return tone;
}

float Swell(float t, float peak) {
  const float s = t < peak ? std::sin(0.5f * kPi * t / peak)
                           : std::cos(0.5f * kPi * (t - peak) / (1.0f - peak));
  return std::max(s, 0.0f) * std::max(s, 0.0f);
}

Samples Whoosh(Noise& noise, float seconds, float from, float to, float peak) {
  Samples whoosh(SamplesIn(seconds));
  Filter filter;
  constexpr float kQ = 1.4f;
  for (std::size_t i = 0; i < whoosh.size(); ++i) {
    const float swell = Swell(Seconds(i) / seconds, peak);
    whoosh[i] =
        filter.Run(noise.Next(), Glide(from, to, swell), kQ).band / kQ * swell;
  }
  return whoosh;
}

void Echo(Samples& sound, float after, float gain) {
  Samples echo = sound;
  Filter filter;
  for (float& sample : echo) {
    sample = filter.Run(sample, 1500.0f).low;
  }
  Mix(sound, echo, after, gain);
}

Samples Swish(Noise& noise, float seconds, float low, float high, float peak) {
  Samples swish(SamplesIn(seconds));
  Filter body;
  Filter edge;
  constexpr float kBodyQ = 1.1f;
  constexpr float kEdgeQ = 5.0f;
  // How far its pitch drops as it passes.
  constexpr float kPast = 0.4f;
  for (std::size_t i = 0; i < swish.size(); ++i) {
    const float t = Seconds(i) / seconds;
    float level = 0.0f;
    float hertz = high;
    if (t < peak) {
      const float up = t / peak;
      level = up * up * std::sqrt(up);
      hertz = Glide(low, high, up * std::sqrt(up));
    } else {
      const float past = (t - peak) / (1.0f - peak);
      level = (1.0f - past) * (1.0f - past);
      hertz = Glide(high, kPast * high, past);
    }
    const float air = noise.Next();
    swish[i] =
        level * (body.Run(air, hertz, kBodyQ).band / kBodyQ +
                 0.6f * edge.Run(air, 1.7f * hertz, kEdgeQ).band / kEdgeQ);
  }
  return swish;
}

namespace {

// As many as the processor takes a step of together.
constexpr std::size_t kLanes = 8;

// A decaying sine by recurrence, from its last two samples, is far cheaper than
// std::sin.
void AddLanes(Samples& mix, std::size_t start, std::span<const Note> notes) {
  std::array<double, kLanes> before{};
  std::array<double, kLanes> last{};
  std::array<double, kLanes> by_last{};
  std::array<double, kLanes> by_before{};
  std::array<float, kLanes> gain{};
  std::array<float, kLanes> rise{};
  std::size_t length = 0;
  for (std::size_t n = 0; n < notes.size(); ++n) {
    const Note& note = notes[n];
    const double turn = 2.0 * std::numbers::pi * note.hertz / kRate;
    const double fall = std::exp(-1.0 / (note.decay * kRate));
    last[n] = std::sin(turn) * fall;
    by_last[n] = 2.0 * fall * std::cos(turn);
    by_before[n] = fall * fall;
    gain[n] = note.gain;
    rise[n] = 1.0f / std::max(note.attack * kRate, 1.0f);
    // Down 50 decibels.
    length = std::max(length, static_cast<std::size_t>(
                                  SamplesIn(note.attack + 5.76f * note.decay)));
  }
  if (mix.size() < start + length) {
    mix.resize(start + length, 0.0f);
  }
  std::array<float, kLanes> now{};
  for (std::size_t i = 0; i < length; ++i) {
    const auto at = static_cast<float>(i);
    for (std::size_t n = 0; n < kLanes; ++n) {
      now[n] = gain[n] * std::min(at * rise[n], 1.0f) *
               static_cast<float>(before[n]);
      const double next = by_last[n] * last[n] - by_before[n] * before[n];
      before[n] = last[n];
      last[n] = next;
    }
    float sum = 0.0f;
    for (const float one : now) {
      sum += one;
    }
    mix[start + i] += sum;
  }
}

}  // namespace

void AddNote(Samples& mix, float at, const Note& note) {
  AddNotes(mix, at, {&note, 1});
}

void AddNotes(Samples& mix, float at, std::span<const Note> notes) {
  const auto start = static_cast<std::size_t>(SamplesIn(at));
  while (!notes.empty()) {
    const std::size_t taken = std::min(kLanes, notes.size());
    AddLanes(mix, start, notes.first(taken));
    notes = notes.subspan(taken);
  }
}

Samples Shing(Noise& noise, float seconds, float pitch) {
  struct Partial {
    float hertz;
    float gain;
  };
  // Mostly above 5 kHz, where a blade glitters without piercing.
  constexpr std::array<Partial, 6> kPartials = {{{3150.0f, 0.3f},
                                                 {5300.0f, 0.7f},
                                                 {6150.0f, 1.0f},
                                                 {7280.0f, 0.8f},
                                                 {8350.0f, 0.6f},
                                                 {9700.0f, 0.4f}}};
  std::vector<Note> notes;
  for (const Partial& partial : kPartials) {
    const float hertz = partial.hertz * pitch * noise.Between(0.98f, 1.02f);
    const float decay = seconds * noise.Between(0.22f, 0.36f);
    // The two beat against each other a few times a second, which shimmers.
    for (const float off : {0.0f, noise.Between(5.0f, 16.0f)}) {
      notes.push_back({.hertz = hertz + off,
                       .decay = decay,
                       .gain = partial.gain,
                       .attack = noise.Between(0.006f, 0.03f)});
    }
  }
  Samples shing;
  AddNotes(shing, 0.0f, notes);
  Mix(shing,
      Hiss(noise, seconds, 7500.0f * pitch, 1.6f, Pass::kBand, 0.02f,
           0.2f * seconds),
      0.0f, 0.8f);
  Normalize(shing, 1.0f);
  return shing;
}

Samples Clang(Noise& noise, float hertz, float ring) {
  struct Partial {
    float ratio;
    float gain;
    float decay;
  };
  // Many of them close together and out of tune, or they ring like a bell.
  constexpr std::array<Partial, 12> kPartials = {{{1.0f, 0.6f, 0.8f},
                                                  {1.183f, 0.55f, 0.6f},
                                                  {1.413f, 0.7f, 0.9f},
                                                  {1.77f, 0.6f, 0.7f},
                                                  {2.21f, 0.35f, 0.8f},
                                                  {2.69f, 0.22f, 0.6f},
                                                  {3.17f, 0.2f, 0.7f},
                                                  {3.61f, 0.22f, 0.5f},
                                                  {4.41f, 0.45f, 0.6f},
                                                  {4.93f, 0.4f, 0.4f},
                                                  {5.43f, 0.4f, 0.5f},
                                                  {6.6f, 0.3f, 0.35f}}};
  // Those that ring as long as each other go together.
  std::vector<Note> notes;
  for (const Partial& partial : kPartials) {
    const float at = hertz * partial.ratio * noise.Between(0.985f, 1.015f);
    for (const auto& [off, gain] :
         {std::pair{1.0f, 1.0f}, {noise.Between(1.003f, 1.009f), 0.6f}}) {
      notes.push_back({.hertz = at * off,
                       .decay = ring * partial.decay,
                       .gain = gain * partial.gain});
    }
  }
  std::ranges::sort(notes, {}, &Note::decay);
  Samples clang;
  AddNotes(clang, 0.0f, notes);
  Normalize(clang, 1.0f);
  return clang;
}

Samples Slice(Noise& noise, float seconds, float high, float low) {
  Samples slice(SamplesIn(seconds));
  Filter filter;
  constexpr float kQ = 0.9f;
  float tear = 1.0f;
  float grip = 1.0f;
  int next = 0;
  for (std::size_t i = 0; i < slice.size(); ++i) {
    const float t = Seconds(i);
    // It catches and lets go a few hundred times a second.
    if (--next <= 0) {
      next = SamplesIn(noise.Between(0.002f, 0.006f));
      grip = noise.Between(0.25f, 1.0f);
    }
    tear += 0.05f * (grip - tear);
    slice[i] =
        filter.Run(noise.Next(), Glide(high, low, t / seconds), kQ).band / kQ *
        tear * Envelope(t, 0.0008f, 0.3f * seconds);
  }
  FadeOut(slice);
  Normalize(slice, 1.0f);
  return slice;
}

Samples Thump(float from, float to, float glide, float decay, float drive) {
  Samples thump(SamplesIn(0.002f + 6.0f * decay));
  Oscillator oscillator;
  for (std::size_t i = 0; i < thump.size(); ++i) {
    const float t = Seconds(i);
    // Within a twentieth of the way there after the glide.
    const float hertz = to + (from - to) * std::exp(-3.0f * t / glide);
    // Half of the fall ahead of the drive, which would hold on to the tail.
    const float level = std::sqrt(Envelope(t, 0.002f, decay));
    thump[i] = level * std::tanh(drive * level * oscillator.Next(hertz));
  }
  FadeOut(thump);
  Normalize(thump, 1.0f);
  return thump;
}

Samples Intake(Noise& noise, float seconds, float pitch) {
  Samples intake = Shing(noise, 0.7f * seconds, 0.8f * pitch);
  intake.resize(SamplesIn(seconds), 0.0f);
  std::ranges::reverse(intake);
  Filter filter;
  constexpr float kQ = 1.2f;
  for (std::size_t i = 0; i < intake.size(); ++i) {
    const float t = Seconds(i) / seconds;
    const float rise = std::exp(5.0f * (t - 1.0f)) * std::min(1.0f, 8.0f * t);
    intake[i] =
        0.35f * intake[i] +
        filter.Run(noise.Next(), Glide(500.0f, 5500.0f, t) * pitch, kQ).band /
            kQ * rise;
  }
  Normalize(intake, 1.0f);
  return intake;
}

namespace {

/// A line of samples that comes back after its length.
class Delay {
 public:
  explicit Delay(std::size_t length) : line_(length, 0.0f) {}

  float Read() const { return line_[at_]; }

  void Write(float sample) {
    line_[at_] = sample;
    at_ = at_ + 1 == line_.size() ? 0 : at_ + 1;
  }

 private:
  std::vector<float> line_;
  std::size_t at_ = 0;
};

/// Smears a click into many, without coloring it.
class Diffuser {
 public:
  explicit Diffuser(std::size_t length) : delay_(length) {}

  float Run(float in) {
    constexpr float kGain = 0.65f;
    const float held = delay_.Read();
    const float kept = in + kGain * held;
    delay_.Write(kept);
    return held - kGain * kept;
  }

 private:
  Delay delay_;
};

}  // namespace

// Four lines that feed each other, after Jot's feedback delay networks.
Stereo Room(const Samples& sent, float seconds) {
  // In samples, about 20 to 40 ms, with few common factors to pile up on.
  constexpr std::array<std::size_t, 4> kLengths = {907, 1187, 1423, 1777};
  std::array<Delay, 4> lines = {Delay(kLengths[0]), Delay(kLengths[1]),
                                Delay(kLengths[2]), Delay(kLengths[3])};
  std::array<float, 4> gains{};
  for (std::size_t l = 0; l < lines.size(); ++l) {
    // Down 60 decibels in `seconds`.
    gains[l] = std::pow(
        10.0f, -3.0f * static_cast<float>(kLengths[l]) / (seconds * kRate));
  }
  std::array<Diffuser, 3> diffusers = {Diffuser(113), Diffuser(241),
                                       Diffuser(421)};
  // How much of a sample each pass round the room takes in, at about 3.5 kHz.
  constexpr float kDull = 0.4f;
  // Keeps the low end dry, or it blurs.
  constexpr float kLow = 0.03f;
  std::array<float, 4> dulled{};
  float low = 0.0f;
  Stereo room;
  const std::size_t length = sent.size() + SamplesIn(seconds);
  room.left.resize(length);
  room.right.resize(length);
  for (std::size_t i = 0; i < length; ++i) {
    float in = i < sent.size() ? sent[i] : 0.0f;
    low += kLow * (in - low);
    in -= low;
    for (Diffuser& diffuser : diffusers) {
      in = diffuser.Run(in);
    }
    float sum = 0.0f;
    std::array<float, 4> back{};
    for (std::size_t l = 0; l < lines.size(); ++l) {
      dulled[l] += kDull * (lines[l].Read() - dulled[l]);
      back[l] = gains[l] * dulled[l];
      sum += back[l];
    }
    for (std::size_t l = 0; l < lines.size(); ++l) {
      lines[l].Write(in + back[l] - 0.5f * sum);
    }
    room.left[i] = 0.5f * in + back[0] + back[1] - back[2];
    room.right[i] = 0.5f * in + back[3] + back[2] - back[1];
  }
  FadeOut(room.left);
  FadeOut(room.right);
  return room;
}

void Hush(Samples& samples, float at) {
  constexpr float kFade = 0.012f;
  const auto end = static_cast<std::size_t>(SamplesIn(at));
  if (samples.size() > end) {
    samples.resize(end);
  }
  const auto fade = static_cast<std::size_t>(SamplesIn(kFade));
  const std::size_t start = end > fade ? end - fade : 0;
  for (std::size_t i = start; i < samples.size(); ++i) {
    samples[i] *= static_cast<float>(end - i - 1) / static_cast<float>(fade);
  }
}

}  // namespace nanommo
