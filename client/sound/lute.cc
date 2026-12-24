#include "client/sound/lute.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <vector>

#include "client/sound/bowing.h"
#include "client/sound/synth.h"
#include "client/sound/tune.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr uint32_t kSeed = 4117;

// The open courses, G C F A D G, as MIDI note numbers.
constexpr std::array<int, 6> kCourses = {43, 48, 53, 57, 62, 67};

// Seconds. The bass sounds this much ahead of the top note above it, and a
// finger takes this long to still a string.
constexpr float kRolled = 0.022f;
constexpr float kStills = 0.07f;

// Seconds in which the soundboard takes up a note.
constexpr float kRises = 0.006f;

// Seconds after which a note that nobody stills has died away.
constexpr float kLongest = 4.5f;

struct Pluck {
  /// Seconds.
  float at = 0.0f;
  float lasts = 0.0f;
  int midi = 0;
  int course = 0;
  float loud = 0.0f;
};

int CourseOf(int midi) {
  int course = 0;
  while (course + 1 < static_cast<int>(kCourses.size()) &&
         kCourses[course + 1] <= midi) {
    ++course;
  }
  return course;
}

// A note rings until its course is plucked again.
std::vector<Pluck> PlucksOf(std::span<const LuteBar> tune) {
  Noise hand(kSeed);
  std::vector<Pluck> plucks;
  const auto add = [&](std::size_t bar, std::size_t eighth, int midi,
                       bool top) {
    if (midi == 0) {
      return;
    }
    const bool first = eighth == 0;
    // Louder toward the middle of a phrase of four bars.
    const float phrase =
        static_cast<float>(bar % 4) + static_cast<float>(eighth) / 6.0f;
    const float swell = 0.12f * std::sin(kPi * phrase / 4.0f);
    const float voice = top ? 0.8f : first ? 0.62f : 0.4f;
    const float late =
        (first && top ? kRolled : 0.0f) + hand.Between(0.0f, 0.007f);
    plucks.push_back(
        {.at = static_cast<float>(kEighth *
                                  static_cast<double>(6 * bar + eighth)) +
               late,
         .midi = midi,
         .course = CourseOf(midi),
         .loud = voice + swell + hand.Between(-0.05f, 0.05f)});
  };
  for (std::size_t bar = 0; bar < tune.size(); ++bar) {
    for (std::size_t eighth = 0; eighth < 6; ++eighth) {
      add(bar, eighth, tune[bar].low[eighth], false);
      add(bar, eighth, tune[bar].top[eighth], true);
    }
  }
  const auto length = static_cast<float>(6.0 * kEighth * tune.size());
  for (std::size_t k = 0; k < plucks.size(); ++k) {
    Pluck& pluck = plucks[k];
    pluck.lasts = kLongest;
    for (std::size_t next = 1; next < plucks.size(); ++next) {
      const Pluck& other = plucks[(k + next) % plucks.size()];
      if (other.course == pluck.course) {
        const float gap = other.at - pluck.at;
        pluck.lasts = std::min(kLongest, gap > 0.0f ? gap : gap + length);
        break;
      }
    }
  }
  return plucks;
}

// Adds a gut string after Karplus and Strong, onto a loop that goes round.
class String {
 public:
  String(float hertz, float detuned) {
    hertz *= std::exp2(detuned / 1200.0f);
    // Seconds to -60 dB, for the lowest partial.
    const float fades = 5.5f * std::pow(110.0f / hertz, 0.5f);
    loss_ = std::pow(10.0f, -3.0f / (hertz * fades));
    constexpr float kCut = 6500.0f;
    pole_ = std::exp(-2.0f * kPi * kCut / kRate);
    // The low pass takes a part of the period.
    const float period = kRate / hertz - pole_ / (1.0f - pole_);
    whole_ = static_cast<std::size_t>(period);
    part_ = period - static_cast<float>(whole_);
    period_ = kRate / hertz;
  }

  void Play(const Pluck& pluck, float gain, Noise& noise, Samples& loop) {
    const auto at = static_cast<std::size_t>(pluck.at * kRate);
    const auto length = static_cast<std::size_t>(std::min(
        (pluck.lasts + kStills) * kRate, static_cast<float>(loop.size())));
    const Samples push = Push(pluck, noise);
    std::vector<float> ring(length + push.size(), 0.0f);
    float low = 0.0f;
    for (std::size_t i = 0; i < length; ++i) {
      const auto back = [&](std::size_t by) {
        return i >= by ? ring[i - by] : 0.0f;
      };
      const float arrives =
          (1.0f - part_) * back(whole_) + part_ * back(whole_ + 1);
      low = arrives + pole_ * (low - arrives);
      ring[i] = loss_ * low + (i < push.size() ? push[i] : 0.0f);
      const float left = static_cast<float>(length - i) / (kStills * kRate);
      const float risen = static_cast<float>(i) / (kRises * kRate);
      const float held = std::min({left, risen, 1.0f});
      loop[(at + i) % loop.size()] +=
          gain * held * held * (3.0f - 2.0f * held) * ring[i];
    }
  }

 private:
  // The quill bends the string at a sixth of its length and lets it go.
  Samples Push(const Pluck& pluck, Noise& noise) const {
    constexpr float kPlace = 0.17f;
    // Peaks after `rises` samples, louder plucks sooner.
    const float rises = (0.00019f - 0.00009f * pluck.loud) * kRate;
    const auto count = static_cast<std::size_t>(10.0f * rises);
    const auto comb = static_cast<std::size_t>(kPlace * period_);
    Samples push(count + comb, 0.0f);
    float rough = 0.0f;
    for (std::size_t i = 0; i < count; ++i) {
      const float t = static_cast<float>(i) / rises;
      rough += 0.25f * (noise.Next() - rough);
      const float bump =
          pluck.loud * t * std::exp(1.0f - t) * (1.0f + 0.9f * rough);
      push[i] += bump;
      push[i + comb] -= bump;
    }
    return push;
  }

  float loss_ = 0.0f;
  float pole_ = 0.0f;
  float period_ = 0.0f;
  std::size_t whole_ = 0;
  float part_ = 0.0f;
};

// The air in the bowl and the lowest modes of the soundboard. `loop` goes round
// twice, which has them ring over its end into its start.
Samples Bodied(const Samples& loop) {
  struct Mode {
    float hertz;
    float q;
    float gain;
  };
  constexpr std::array<Mode, 8> kModes = {{{118.0f, 5.0f, 0.55f},
                                           {212.0f, 7.0f, 0.8f},
                                           {305.0f, 8.0f, 0.6f},
                                           {418.0f, 9.0f, 0.55f},
                                           {560.0f, 9.0f, 0.4f},
                                           {760.0f, 8.0f, 0.34f},
                                           {1080.0f, 6.0f, 0.36f},
                                           {1750.0f, 3.0f, 0.3f}}};
  std::array<Filter, kModes.size()> modes;
  Filter board;
  Filter rumble;
  Samples out(loop.size(), 0.0f);
  for (std::size_t i = 0; i < 2 * loop.size(); ++i) {
    const float in = rumble.Run(loop[i % loop.size()], 70.0f).high;
    float sum = 0.6f * board.Run(in, 5200.0f, 0.6f).low;
    for (std::size_t k = 0; k < kModes.size(); ++k) {
      const auto& [hertz, q, gain] = kModes[k];
      sum += gain / q * modes[k].Run(in, hertz, q).band;
    }
    out[i % loop.size()] = sum;
  }
  return out;
}

// Off the walls of a courtyard, 12 to 40 m away, each time duller.
void AddEcho(Samples& loop) {
  struct Wall {
    float seconds;
    float gain;
  };
  constexpr std::array<Wall, 7> kWalls = {{{0.071f, 0.1f},
                                           {0.097f, 0.085f},
                                           {0.139f, 0.07f},
                                           {0.176f, 0.055f},
                                           {0.223f, 0.045f},
                                           {0.291f, 0.03f},
                                           {0.367f, 0.02f}}};
  const Samples dry = loop;
  const std::size_t length = loop.size();
  for (const auto& [seconds, gain] : kWalls) {
    const auto delay = static_cast<std::size_t>(seconds * kRate);
    const float share = 0.5f - 1.1f * seconds;
    float low = 0.0f;
    for (std::size_t i = 0; i < 2 * length; ++i) {
      low += share * (dry[i % length] - low);
      if (i >= length) {
        loop[(i + delay) % length] += gain * low;
      }
    }
  }
}

// Turns loud moments down by a part of what they are over quiet ones, from the
// peaks within 30 ms.
void Even(Samples& loop) {
  constexpr float kPart = 0.35f;
  constexpr float kQuiet = 0.05f;
  constexpr std::size_t kStep = kRate / 100;
  constexpr std::size_t kAround = 3;
  Normalize(loop, 1.0f);
  const std::size_t steps = loop.size() / kStep;
  if (steps == 0) {
    return;
  }
  std::vector<float> peaks(steps, kQuiet);
  for (std::size_t i = 0; i < loop.size(); ++i) {
    float& peak = peaks[std::min(i / kStep, steps - 1)];
    peak = std::max(peak, std::abs(loop[i]));
  }
  std::vector<float> gains(steps);
  for (std::size_t step = 0; step < steps; ++step) {
    float peak = 0.0f;
    for (std::size_t k = 0; k <= 2 * kAround; ++k) {
      peak = std::max(peak, peaks[(step + steps + k - kAround) % steps]);
    }
    gains[step] = std::pow(peak, -kPart);
  }
  for (std::size_t i = 0; i < loop.size(); ++i) {
    const std::size_t step = i / kStep;
    const float part =
        static_cast<float>(i % kStep) / static_cast<float>(kStep);
    loop[i] *= std::lerp(gains[step % steps], gains[(step + 1) % steps], part);
  }
}

}  // namespace

Samples LuteSound(std::span<const LuteBar> tune,
                  const std::atomic<bool>& stop) {
  Samples loop(static_cast<std::size_t>(6.0 * kEighth * kRate *
                                        static_cast<double>(tune.size())),
               0.0f);
  Noise noise(kSeed + 1);
  for (const Pluck& pluck : PlucksOf(tune)) {
    if (stop.load(std::memory_order_relaxed)) {
      return {};
    }
    const auto hertz = static_cast<float>(Hertz(pluck.midi));
    // Two strings to a course, but for the top one.
    String(hertz, 0.0f).Play(pluck, 0.65f, noise, loop);
    if (pluck.course + 1 < static_cast<int>(kCourses.size())) {
      String(hertz, 1.3f).Play(pluck, 0.35f, noise, loop);
    }
  }
  loop = Bodied(loop);
  AddEcho(loop);
  Even(loop);
  Normalize(loop, 0.8f);
  return loop;
}

}  // namespace nanommo
