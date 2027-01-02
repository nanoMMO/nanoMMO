#include "client/sound/violin.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include "client/sound/bowing.h"
#include "client/sound/synth.h"
#include "client/sound/tune.h"
#include "client/sound/xorshift.h"

namespace nanommo {

namespace {

constexpr double kPi = std::numbers::pi;

// The strings run at a multiple of kRate, against aliasing of the slips.
constexpr int kOver = 4;
constexpr double kFineRate = kOver * static_cast<double>(kRate);

// Samples synthesized ahead of the loop, 1.5 s for the echo at the start. With
// kBowSeed it decides how the string catches at the start of a few notes, which
// moves their level by up to 3 dB.
constexpr std::size_t kRunUp = 66165;
// Seconds over which the start of the loop fades in from what follows the end.
constexpr double kSeam = 0.03;

// Width of the sums that the compiler vectorizes.
constexpr std::size_t kLanes = 8;

constexpr uint32_t kBodySeed = 39;
constexpr uint32_t kRatchetSeed = 77;
constexpr uint32_t kBowSeed = 968188002u;

double Amplitude(double decibels) { return std::pow(10.0, decibels / 20.0); }

float Sum(const std::array<float, kLanes>& lanes) {
  float sum = 0.0f;
  for (const float lane : lanes) {
    sum += lane;
  }
  return sum;
}

/// Sum of two-pole band-passes with unit gain at their peaks.
class Resonators {
 public:
  explicit Resonators(double rate) : rate_(rate) {}

  void Add(double hertz, double q, double gain) {
    if (count_ == lanes_.size() * kLanes) {
      lanes_.emplace_back();
    }
    const double w = 2.0 * kPi * hertz / rate_;
    const double alpha = std::sin(w) / (2.0 * q);
    Lanes& lanes = lanes_.back();
    const std::size_t at = count_++ % kLanes;
    lanes.in[at] = static_cast<float>(alpha / (1.0 + alpha));
    lanes.once[at] = static_cast<float>(-2.0 * std::cos(w) / (1.0 + alpha));
    lanes.twice[at] = static_cast<float>((1.0 - alpha) / (1.0 + alpha));
    lanes.gain[at] = static_cast<float>(gain);
  }

  float Run(float in) {
    // Keeps the states out of the denormals, which are slow on x86.
    constexpr float kTiny = 1e-20f;
    const float change = in - before_[1];
    before_ = {in, before_[0]};
    std::array<float, kLanes> sums{};
    for (Lanes& l : lanes_) {
      for (std::size_t i = 0; i < kLanes; ++i) {
        const float out =
            l.in[i] * change - l.once[i] * l.last[i] - l.twice[i] * l.older[i];
        l.older[i] = l.last[i];
        l.last[i] = out + kTiny;
        sums[i] += l.gain[i] * out;
      }
    }
    return Sum(sums);
  }

  /// Transfer function.
  std::complex<double> At(double hertz) const {
    const std::complex<double> z = std::polar(1.0, -2.0 * kPi * hertz / rate_);
    std::complex<double> sum;
    for (std::size_t k = 0; k < count_; ++k) {
      const Lanes& l = lanes_[k / kLanes];
      const std::size_t i = k % kLanes;
      sum += static_cast<double>(l.gain[i] * l.in[i]) * (1.0 - z * z) /
             (1.0 + static_cast<double>(l.once[i]) * z +
              static_cast<double>(l.twice[i]) * z * z);
    }
    return sum;
  }

 private:
  using Lane = std::array<float, kLanes>;
  struct Lanes {
    Lane in{};
    Lane once{};
    Lane twice{};
    Lane gain{};
    Lane last{};
    Lane older{};
  };

  double rate_;
  std::size_t count_ = 0;
  std::vector<Lanes> lanes_;
  std::array<float, 2> before_{};
};

class DelayLine {
 public:
  void Write(float in) {
    samples_[at_] = in;
    at_ = (at_ + 1) % kSize;
  }

  /// Third-order Lagrange interpolation. 1 is the newest sample, and the
  /// shortest delay is 2.
  float Read(double delay) const {
    delay = std::max(delay, 2.0);
    const auto whole = static_cast<std::size_t>(delay);
    const auto f = static_cast<float>(delay - static_cast<double>(whole));
    const auto back = [&](std::size_t by) {
      return samples_[(at_ + kSize - by) % kSize];
    };
    const float up = f + 1.0f;
    const float down = f - 1.0f;
    const float far = f - 2.0f;
    return -f * down * far / 6.0f * back(whole - 1) +
           up * down * far / 2.0f * back(whole) -
           up * f * far / 2.0f * back(whole + 1) +
           up * f * down / 6.0f * back(whole + 2);
  }

 private:
  // Samples of kFineRate, more than the 900 in a period of the G string. A
  // power of two.
  static constexpr std::size_t kSize = 1024;

  std::vector<float> samples_ = std::vector<float>(kSize, 0.0f);
  std::size_t at_ = 0;
};

/// One-pole low pass.
class LowPass {
 public:
  explicit LowPass(double hertz)
      : pole_(std::exp(-2.0 * kPi * hertz / kFineRate)),
        share_(static_cast<float>(1.0 - pole_)) {}

  float Run(float in) {
    out_ += share_ * (in - out_);
    return out_;
  }

  /// Delay at low frequencies, in samples.
  double delay() const { return pole_ / (1.0 - pole_); }

 private:
  double pole_;
  float share_;
  float out_ = 0.0f;
};

/// The bow on a string, at one sample.
struct Contact {
  float hertz;
  float stopped;
  float force;
  float speed;
  float beta;
  /// Factor on the friction.
  float friction;
};

/// Digital waveguide of a bowed string, after McIntyre, Schumacher and
/// Woodhouse. The two pairs of delay lines carry the velocity of transverse and
/// of torsional waves between the bow and both ends.
///
///   nut --(1 - beta) * period--> bow --beta * period--> bridge --> body
///    ^                            |                       |
///    +----------------------------+-----------------------+
class BowedString {
 public:
  explicit BowedString(double impedance)
      : impedance_(static_cast<float>(impedance)),
        give_(1.0f / (2.0f * impedance_)),
        twist_give_(give_ / kTorsion) {}

  /// Returns the force on the bridge, whose velocity is `bridge`.
  float Run(const Contact& bow, float bridge) {
    const double period = kFineRate / bow.hertz;
    const float arrives =
        to_bridge_.Read(bow.beta * period - bridge_loss_.delay());
    const float back = kBridgeGain * bridge_loss_.Run(arrives);
    const float from_bridge = bridge - back;
    const float from_nut =
        -(kOpenGain + (kStoppedGain - kOpenGain) * bow.stopped) *
        nut_loss_.Run(
            to_nut_.Read((1.0 - bow.beta) * period - nut_loss_.delay()));
    float pull = 0.0f;
    if (bow.force > kTouches) {
      pull = Twist(bow, period, from_nut + from_bridge);
    } else {
      sticks_ = false;
      twist_nut_ = twist_bridge_ = 0.0f;
      twist_to_bridge_.Write(0.0f);
      twist_to_nut_.Write(0.0f);
    }
    to_bridge_.Write(from_nut + pull * give_);
    to_nut_.Write(from_bridge + pull * give_);
    return impedance_ * (arrives + back);
  }

 private:
  static constexpr float kTouches = 1e-4f;
  // Reflection at the nut, for an open string and under a finger.
  static constexpr float kOpenGain = 0.9955f;
  static constexpr float kStoppedGain = 0.984f;
  static constexpr float kBridgeGain = 0.997f;
  // Torsional over transverse impedance.
  static constexpr float kTorsion = 2.6f;

  float Twist(const Contact& bow, double period, float arrives);
  float Friction(float apart, float give, const Contact& bow);

  const float impedance_;
  /// Velocity per force at the bow, of transverse and of torsional waves.
  const float give_;
  const float twist_give_;
  DelayLine to_nut_;
  DelayLine to_bridge_;
  DelayLine twist_to_nut_;
  DelayLine twist_to_bridge_;
  LowPass nut_loss_{9000.0};
  LowPass bridge_loss_{14000.0};
  float twist_nut_ = 0.0f;
  float twist_bridge_ = 0.0f;
  bool sticks_ = true;
};

/// Runs the torsional waves and returns the force of the bow. `arrives` is the
/// velocity of the transverse waves at the bow.
float BowedString::Twist(const Contact& bow, double period, float arrives) {
  // Speed of torsional waves over that of transverse waves.
  constexpr double kFaster = 5.2;
  constexpr float kLoss = 0.6f;
  const float nut =
      -0.95f * twist_to_nut_.Read((1.0 - bow.beta) * period / kFaster);
  const float bridge =
      -0.93f * twist_to_bridge_.Read(bow.beta * period / kFaster);
  twist_nut_ += kLoss * (nut - twist_nut_);
  twist_bridge_ += kLoss * (bridge - twist_bridge_);
  const float free = arrives + twist_nut_ + twist_bridge_;
  const float pull = Friction(bow.speed - free, give_ + twist_give_, bow);
  twist_to_bridge_.Write(twist_nut_ + pull * twist_give_);
  twist_to_nut_.Write(twist_bridge_ + pull * twist_give_);
  return pull;
}

/// Force on a string that would move `apart` slower than the bow without it.
/// Friction falls with the velocity v of the slip, as
///
///   mu(v) = slides + (sticks - slides) / (1 + v / kSlip)
///
/// The line of the string, force = (apart - v) / give, can cross that curve
/// more than once. Friedlander's rule keeps the state of the sample before.
float BowedString::Friction(float apart, float give, const Contact& bow) {
  constexpr float kSlip = 0.05f;
  const float sticks = 1.05f * bow.friction * bow.force;
  const float slides = 0.32f * bow.friction * bow.force;
  const float side = apart < 0.0f ? -1.0f : 1.0f;
  const float most = std::abs(apart);
  const bool can_stick = most <= give * sticks;
  if (sticks_ && can_stick) {
    return apart / give;
  }
  // Root of a quadratic in v.
  const float p = kSlip - (most - give * slides);
  const float q = -(most - give * sticks) * kSlip;
  const float inside = p * p - 4.0f * q;
  const float v = inside >= 0.0f ? 0.5f * (-p + std::sqrt(inside)) : -1.0f;
  sticks_ = v <= 0.0f || (can_stick && v < 1e-4f);
  if (!sticks_) {
    return side * (slides + (sticks - slides) / (1.0f + v / kSlip));
  }
  return can_stick ? apart / give : side * sticks;
}

/// Low pass at 19.5 kHz ahead of the decimation from kFineRate to kRate, a
/// windowed sinc with 97 taps.
class Decimator {
 public:
  Decimator() {
    double sum = 0.0;
    for (int i = -kHalf; i <= kHalf; ++i) {
      const double x = 2.0 * kPi * 19500.0 / kFineRate * i;
      const double blackman = 0.42 + 0.5 * std::cos(kPi * i / kHalf) +
                              0.08 * std::cos(2.0 * kPi * i / kHalf);
      const double tap = blackman * (i == 0 ? 1.0 : std::sin(x) / x);
      taps_[kSize - 1 - kHalf + i] = static_cast<float>(tap);
      sum += tap;
    }
    for (float& tap : taps_) {
      tap /= static_cast<float>(sum);
    }
  }

  void Write(float in) {
    // Twice, which keeps the last kSize samples in one piece.
    samples_[at_] = samples_[at_ + kSize] = in;
    at_ = (at_ + 1) % kSize;
  }

  float Read() const {
    std::array<float, kLanes> sums{};
    for (std::size_t from = 0; from < kSize; from += kLanes) {
      for (std::size_t i = 0; i < kLanes; ++i) {
        sums[i] += taps_[from + i] * samples_[at_ + from + i];
      }
    }
    return Sum(sums);
  }

 private:
  static constexpr int kHalf = 48;
  // 2 * kHalf + 1, rounded up to whole lanes.
  static constexpr std::size_t kSize = 104;

  std::array<float, kSize> taps_{};
  std::array<float, 2 * kSize> samples_{};
  std::size_t at_ = 0;
};

/// From the force on the bridge to the sound, to both sides of the violin and
/// as their mean.
struct Body {
  Resonators left{kRate};
  Resonators right{kRate};
  Resonators mono{kRate};
};

/// The lowest modes are A0, CBR, B1- and B1+, near the averages that Bissinger
/// measured. Those of the plates above them are random.
Body MakeBody() {
  Body body;
  Xorshift random(kBodySeed);
  // `spread` is how far the gains of the sides differ.
  const auto add = [&](double hertz, double q, double decibels, double spread) {
    const double gain =
        (random.Uniform() < 0.5f ? -1.0 : 1.0) * Amplitude(decibels);
    const double left = gain * (1.0 + spread * random.Next());
    const double right = gain * (1.0 + spread * random.Next());
    body.left.Add(hertz, q, left);
    body.right.Add(hertz, q, right);
    body.mono.Add(hertz, q, 0.5 * (left + right));
  };
  add(277.0, 20.0, 1.0, 0.05);
  add(405.0, 45.0, -13.0, 0.1);
  add(462.0, 42.0, 2.0, 0.08);
  add(548.0, 42.0, 2.5, 0.08);
  // Modes per band, as a multiple of a violin's.
  constexpr double kDense = 1.5;
  for (double hertz = 640.0; hertz < 13000.0;) {
    const double hill = std::log2(hertz / 2500.0) / 0.7;
    const double nasal = std::log2(hertz / 1300.0) / 0.4;
    double decibels = -5.0 - 5.0 * std::log10(kDense) +
                      2.0 * std::exp(-hill * hill) -
                      2.0 * std::exp(-nasal * nasal);
    decibels -= 14.0 * std::max(std::log2(hertz / 3600.0), 0.0);
    decibels -= 3.6 * std::max(std::log2(hertz / 1100.0), 0.0);
    const double q = 34.0 * random.Between(0.7f, 1.35f);
    decibels += random.Between(-4.0f, 3.0f);
    add(hertz, q, decibels, std::min(1.2, hertz / 2200.0));
    const double step = hertz < 2000.0 ? random.Between(45.0f, 90.0f)
                                       : random.Between(60.0f, 130.0f);
    hertz += step * (1.0 + hertz / 9000.0) / kDense;
  }
  return body;
}

/// Level of a sawtooth through the body, in dB.
double Loud(const Body& body, double hertz) {
  double power = 0.0;
  for (int harmonic = 1; harmonic * hertz < 6000.0; ++harmonic) {
    power += (std::norm(body.left.At(harmonic * hertz)) +
              std::norm(body.right.At(harmonic * hertz))) /
             (harmonic * harmonic);
  }
  return 10.0 * std::log10(power);
}

/// Factor on the bow's speed for each note, which makes up for 70% of what the
/// body adds to the level or takes from it.
std::vector<double> Lean(std::span<const TuneNote> tune, const Body& body) {
  constexpr int kLow = 60;
  constexpr int kHigh = 84;
  double mean = 0.0;
  for (int midi = kLow; midi < kHigh; ++midi) {
    mean += Loud(body, Hertz(midi)) / (kHigh - kLow);
  }
  std::vector<double> lean;
  lean.reserve(tune.size());
  for (const TuneNote& note : tune) {
    if (note.midi == 0) {
      lean.push_back(1.0);
      continue;
    }
    // Over the width of the vibrato.
    double loud = 0.0;
    for (const double off : {-0.3, 0.0, 0.3}) {
      loud += Loud(body, Hertz(note.midi + off)) / 3.0;
    }
    lean.push_back(std::clamp(Amplitude(0.7 * (mean - loud)), 0.55, 1.6));
  }
  return lean;
}

/// Echo of a square of 15 by 19 m with stone walls, where the listener is 5 m
/// from the violinist, folded to mono. Image sources give the first
/// reflections, and a feedback delay network the tail.
class Square {
 public:
  Square();

  /// Returns the echo without `in`.
  float Run(float in);

 private:
  /// The reflections off the same number of walls, with one low pass.
  struct Bounce {
    struct Path {
      std::size_t delay;
      float gain;
    };
    std::vector<Path> paths;
    float share = 1.0f;
    float low = 0.0f;
  };
  struct Ring {
    std::vector<float> samples;
    std::size_t at = 0;

    explicit Ring(std::size_t size) : samples(size, 0.0f) {}
    float& now() { return samples[at]; }
    void Step() { at = at + 1 < samples.size() ? at + 1 : 0; }
  };
  struct Line {
    Ring ring;
    float gain;
    /// In the output.
    float share;
    float low = 0.0f;
  };

  void Reflect(int across, int along);
  float Early();
  float Late();

  std::array<Bounce, 4> bounces_;
  /// Input of the last 370 ms, a power of two in size.
  std::vector<float> past_ = std::vector<float>(16384, 0.0f);
  std::size_t at_ = 0;
  std::array<Ring, 3> diffusers_ = {Ring(347), Ring(509), Ring(761)};
  std::vector<Line> lines_;
  float rumble_ = 0.0f;
};

Square::Square() {
  // Off the ground.
  bounces_[0] = {.paths = {{.delay = 92, .gain = 0.235f}}, .share = 0.5f};
  const int most = static_cast<int>(bounces_.size()) - 1;
  for (int walls = 1; walls <= most; ++walls) {
    bounces_[walls].share = 0.65f - 0.12f * static_cast<float>(walls);
  }
  for (int across = -most; across <= most; ++across) {
    const int left = most - std::abs(across);
    for (int along = -left; along <= left; ++along) {
      if (across != 0 || along != 0) {
        Reflect(across, along);
      }
    }
  }
  constexpr double kDecay = 1.15;  // Seconds to -60 dB.
  constexpr float kLate = 0.16f;
  constexpr std::array<std::size_t, 8> kSizes = {1571, 1879, 2207, 2543,
                                                 2903, 3253, 3607, 4019};
  // Sum of the signs that the two sides of a stereo echo had.
  constexpr std::array<float, 8> kShares = {1.0f,  -1.0f, 1.0f,  -0.5f,
                                            -0.5f, 1.0f,  -1.0f, 1.0f};
  for (std::size_t i = 0; i < kSizes.size(); ++i) {
    const double seconds = static_cast<double>(kSizes[i]) / kRate;
    lines_.push_back(
        {.ring = Ring(kSizes[i]),
         .gain = static_cast<float>(Amplitude(-60.0 * seconds / kDecay)),
         .share = kLate * kShares[i]});
  }
}

/// Adds the image of the player behind `across` and `along` walls, negative to
/// the left and to the front.
void Square::Reflect(int across, int along) {
  constexpr double kSound = 343.0;  // Meters per second.
  constexpr double kEarly = 0.84;
  constexpr double kWall = 0.72;
  struct Place {
    double x;
    double y;
  };
  // Meters.
  constexpr Place kSize = {.x = 15.0, .y = 19.0};
  constexpr Place kPlayer = {.x = 6.0, .y = 7.0};
  constexpr Place kListener = {.x = 8.5, .y = 11.3};
  const auto image = [](int walls, double size, double at) {
    return walls % 2 == 0 ? walls * size + at : (walls + 1) * size - at;
  };
  const double x = image(across, kSize.x, kPlayer.x) - kListener.x;
  const double y = image(along, kSize.y, kPlayer.y) - kListener.y;
  const double away = std::hypot(x, y);
  const double direct =
      std::hypot(kPlayer.x - kListener.x, kPlayer.y - kListener.y);
  const int walls = std::abs(across) + std::abs(along);
  // Mean of the gains of a stereo panner.
  const double pan = x / away;
  const double fold =
      0.5 * (std::sqrt(0.5 - 0.4 * pan) + std::sqrt(0.5 + 0.4 * pan));
  const double sign = walls % 2 == 0 ? -1.0 : 1.0;
  bounces_[walls].paths.push_back(
      {.delay = static_cast<std::size_t>((away - direct) / kSound * kRate),
       .gain = static_cast<float>(sign * kEarly * fold * direct / away *
                                  std::pow(kWall, walls))});
}

float Square::Run(float in) {
  past_[at_] = in;
  const float echo = Early() + Late();
  at_ = (at_ + 1) % past_.size();
  return echo;
}

float Square::Early() {
  float sum = 0.0f;
  for (Bounce& bounce : bounces_) {
    float arrives = 0.0f;
    for (const auto& [delay, gain] : bounce.paths) {
      arrives += gain * past_[(at_ + past_.size() - delay) % past_.size()];
    }
    bounce.low += bounce.share * (arrives - bounce.low);
    sum += bounce.low;
  }
  return sum;
}

float Square::Late() {
  constexpr std::size_t kDelay = 1234;  // 28 ms.
  float in = past_[(at_ + past_.size() - kDelay) % past_.size()];
  rumble_ += 0.02f * (in - rumble_);
  in -= rumble_;
  // Schroeder's all-pass filters.
  constexpr float kSpread = 0.62f;
  for (Ring& ring : diffusers_) {
    const float out = ring.now() - kSpread * in;
    ring.now() = in + kSpread * out;
    ring.Step();
    in = out;
  }
  float all = 0.0f;
  float out = 0.0f;
  for (Line& line : lines_) {
    line.low += 0.42f * (line.ring.now() - line.low);
    all += line.gain * line.low;
    out += line.share * line.gain * line.low;
  }
  // A Householder matrix mixes the lines without a loss.
  const float mixed = in - 2.0f / static_cast<float>(lines_.size()) * all;
  for (Line& line : lines_) {
    line.ring.now() = mixed + line.gain * line.low;
    line.ring.Step();
  }
  return out;
}

/// Adds the click of a pawl on a brass wheel in a wooden case. The part ahead
/// of the first sample is left out.
void AddClick(Samples& samples, double at, double gain, bool low,
              Xorshift& random) {
  struct Part {
    double hertz;
    double q;
    double gain;
  };
  const std::array<Part, 7> parts = {{{low ? 390.0 : 460.0, 7.0, 0.8},
                                      {870.0, 9.0, 0.7},
                                      {1650.0, 14.0, 0.5},
                                      {2900.0, 22.0, 0.55},
                                      {4350.0, 30.0, 0.5},
                                      {6100.0, 34.0, 0.35},
                                      {8300.0, 30.0, 0.18}}};
  Resonators click(kRate);
  for (const Part& part : parts) {
    const double hertz = part.hertz * random.Between(0.97f, 1.03f);
    click.Add(hertz, part.q,
              0.475 * gain * part.gain * part.q * random.Between(0.7f, 1.2f));
  }
  constexpr int kLasts = 4000;
  constexpr int kContact = 9;  // Samples.
  const auto start = static_cast<std::ptrdiff_t>(at * kRate);
  if (start + kLasts < 0 || start >= std::ssize(samples)) {
    return;
  }
  for (int i = 0; i < kLasts; ++i) {
    const double push =
        i < kContact
            ? 0.5 - 0.5 * std::cos(2.0 * kPi * (i + 1) / (kContact + 1))
            : 0.0;
    const float out = click.Run(static_cast<float>(push));
    if (start + i >= 0 && start + i < std::ssize(samples)) {
      samples[start + i] += out;
    }
  }
}

/// Adds the ratchet of the clockwork, four clicks a beat that swell and fade
/// over eight bars. `from` is the time of the first sample in the tune.
void AddRatchet(Samples& samples, std::span<const TuneNote> tune, double from) {
  constexpr double kLoud = 0.055;
  double at = -SecondsOf(tune) - from;
  for (int pass = 0; pass < 3; ++pass) {
    Xorshift random(kRatchetSeed);
    // In quarters of a beat.
    int tick = 0;
    double beats = 0.0;
    for (const TuneNote& note : tune) {
      for (; tick < 4.0 * (beats + note.beats) - 1e-6; ++tick) {
        const double when =
            at + (tick / 4.0 - beats) * kBeat + random.Between(-0.004f, 0.004f);
        const double wave =
            std::max(0.0, std::sin(2.0 * kPi * (tick / 96.0 - 0.1)));
        const bool strong = tick % 2 == 0;
        const double gain = kLoud * (0.12 + 0.88 * wave) *
                            (strong ? 1.0 : 0.45) * random.Between(0.7f, 1.1f);
        AddClick(samples, when, gain, strong, random);
      }
      const double end = at + SecondsOf(note);
      if (note.hold > 0.0) {
        // The spring slips, and the next tooth catches it.
        AddClick(samples, at + note.beats * kBeat + 0.3 * note.hold,
                 0.7 * kLoud, false, random);
        AddClick(samples, end - 0.1, 1.6 * kLoud, true, random);
      }
      beats += note.beats;
      at = end;
    }
  }
}

/// Four strings on one bridge and body.
class Violin {
 public:
  explicit Violin(Resonators body) : body_(std::move(body)) {
    // The strings hear each other through the bridge.
    constexpr double kCouple = 0.02;
    bridge_.Add(277.0, 20.0, 0.25 * kCouple);
    bridge_.Add(462.0, 42.0, 0.8 * kCouple);
    bridge_.Add(548.0, 42.0, kCouple);
    bridge_.Add(950.0, 20.0, 0.4 * kCouple);
    bridge_.Add(2400.0, 4.0, 0.3 * kCouple);
  }

  /// `at` is the sample between the frames `from` and `to`.
  float Run(const BowingHands& from, const BowingHands& to, int at) {
    for (int i = 0; i < kOver; ++i) {
      constexpr float kFrame = kHandSamples * kOver;
      Bow(from, to, static_cast<float>(at * kOver + i) / kFrame);
    }
    const float force = decimator_.Read();
    steady_ += 0.003f * (force - steady_);
    return body_.Run(force - steady_);
  }

 private:
  void Bow(const BowingHands& from, const BowingHands& to, float share);

  // Relative impedances from G to E.
  std::array<BowedString, kOpenStrings.size()> strings_ = {
      BowedString(0.31), BowedString(0.25), BowedString(0.2),
      BowedString(0.165)};
  Resonators bridge_{kFineRate};
  /// Velocity of the bridge.
  float moves_ = 0.0f;
  Resonators body_;
  Decimator decimator_;
  float steady_ = 0.0f;
  Xorshift noise_{kBowSeed};
  float hiss_ = 0.0f;
  float hair_ = 0.0f;
};

/// One sample of the strings, at `share` of the way between two frames.
void Violin::Bow(const BowingHands& from, const BowingHands& to, float share) {
  hiss_ += 0.45f * (noise_.Next() - hiss_);
  hair_ += 0.06f * (noise_.Next() - hair_);
  const auto between = [share](float a, float b) {
    return a + share * (b - a);
  };
  const float speed = between(from.speed, to.speed);
  const float jerk = 0.45f * hair_ * std::abs(speed);
  float force = 0.0f;
  for (std::size_t i = 0; i < strings_.size(); ++i) {
    const Touch& a = from.strings[i];
    const Touch& b = to.strings[i];
    force += strings_[i].Run({.hertz = between(a.hertz, b.hertz),
                              .stopped = between(a.stopped, b.stopped),
                              .force = between(a.force, b.force),
                              .speed = speed + jerk,
                              .beta = between(from.beta, to.beta),
                              .friction = 1.0f + 0.357f * from.rough * hiss_},
                             moves_);
  }
  moves_ = bridge_.Run(force);
  decimator_.Write(force);
}

}  // namespace

Samples ViolinSound(std::span<const TuneNote> tune,
                    const std::atomic<bool>& stop) {
  const double seconds = SecondsOf(tune);
  const auto length = static_cast<std::size_t>(seconds * kRate);
  const auto seam = static_cast<std::size_t>(kSeam * kRate);
  // Time of the first sample, at the end of the pass before the loop.
  const double from =
      (static_cast<double>(length) - static_cast<double>(kRunUp)) / kRate -
      seconds;
  const Body body = MakeBody();
  const std::vector<BowingHands> hands =
      Perform(tune, Lean(tune, body), from, seconds + kSeam);
  Samples samples(kRunUp + length + seam, 0.0f);
  AddRatchet(samples, tune, from);
  Violin violin(body.mono);
  Square square;
  for (std::size_t i = 0; i < samples.size(); ++i) {
    const std::size_t frame = i / kHandSamples;
    const int at = static_cast<int>(i % kHandSamples);
    if (at == 0 && stop.load(std::memory_order_relaxed)) {
      return {};
    }
    samples[i] += violin.Run(hands[frame], hands[frame + 1], at);
    samples[i] += square.Run(samples[i]);
  }
  samples.erase(samples.begin(),
                samples.begin() + static_cast<std::ptrdiff_t>(kRunUp));
  for (std::size_t i = 0; i < seam; ++i) {
    const float in = static_cast<float>(i) / static_cast<float>(seam);
    samples[i] = in * samples[i] + (1.0f - in) * samples[length + i];
  }
  samples.resize(length);
  Normalize(samples, 0.8f);
  return samples;
}

}  // namespace nanommo
