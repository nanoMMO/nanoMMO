#include "client/sound/bowing.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "client/sound/tune.h"
#include "client/sound/xorshift.h"

namespace nanommo {

namespace {

constexpr double kPi = std::numbers::pi;

// Seconds. Notes closer than this follow each other without a rest.
constexpr double kJoined = 0.01;
// Seconds that a finger stays down after a note.
constexpr double kRelease = 0.1;
// Seconds in which the bow leaves the string ahead of a rest.
constexpr double kLift = 0.16;
// Seconds in which the bow crosses to another string.
constexpr double kCross = 0.022;

// Seeds, to which the number of the note is added.
constexpr uint32_t kFingerSeed = 1000;
constexpr uint32_t kBowSeed = 5000;
constexpr uint32_t kTimingSeed = 9000;

/// A note and when it plays, in seconds.
struct Event {
  double on;
  double off;
  const TuneNote* note;
  double hertz;
  double lean;
  /// Number of the note in the tune, without the rests.
  uint32_t number;

  double lasts() const { return off - on; }
};

/// Smoothstep.
double Smooth(double x) {
  x = std::clamp(x, 0.0, 1.0);
  return x * x * (3.0 - 2.0 * x);
}

/// Upper half of a smoothstep, from 0 at 0 to 1 at 1, odd around 0.
double Rise(double x) {
  return 2.0 * Smooth(0.5 + 0.5 * std::min(x, 1.0)) - 1.0;
}

double Bump(double x) { return std::exp(-x * x); }

bool Follows(const Event& before, const Event& after) {
  return after.on - before.off < kJoined;
}

/// How far a fermata has slowed the clockwork, in [0, 1]. It starts after
/// `share` of the written note and takes `over` times the length of the hold.
double Slowed(const Event& event, double in, double share, double over) {
  const double hold = event.note->hold;
  return hold > 0.0
             ? Smooth((in - (event.lasts() - hold) * share) / (hold * over))
             : 0.0;
}

/// The tune three times over, from one length before 0.
std::vector<Event> Events(std::span<const TuneNote> tune,
                          std::span<const double> lean) {
  constexpr float kLoose = 0.009f;  // Seconds.
  std::vector<Event> events;
  double at = -SecondsOf(tune);
  for (int pass = 0; pass < 3; ++pass) {
    uint32_t number = 0;
    for (std::size_t i = 0; i < tune.size(); ++i) {
      const double off = at + SecondsOf(tune[i]);
      if (tune[i].midi != 0) {
        events.push_back({.on = at,
                          .off = off,
                          .note = &tune[i],
                          .hertz = Hertz(tune[i].midi),
                          .lean = lean[i],
                          .number = number++});
      }
      at = off;
    }
  }
  for (std::size_t i = 1; i < events.size(); ++i) {
    Xorshift random(kTimingSeed + events[i].number);
    const double late = random.Next() * kLoose;
    if (Follows(events[i - 1], events[i])) {
      events[i - 1].off += late;
    }
    events[i].on += late;
  }
  return events;
}

/// Deviation of a stopped note from the pitch, in cents. The vibrato sets in
/// late, grows, and ends ahead of the note.
class Vibrato {
 public:
  Vibrato(const Event& event, bool open, const Xorshift& random)
      : event_(event), random_(random) {
    const double lasts = event.lasts();
    wait_ = random_.Between(0.16f, 0.3f) * std::min(1.0, lasts / 1.2) + 0.05;
    grow_ = random_.Between(0.3f, 0.5f);
    if (!open) {
      depth_ = kDepth * event.note->vibrato * (0.75 + 0.5 * event.note->loud) *
               random_.Between(0.85f, 1.15f);
    }
    if (lasts < 0.5) {
      depth_ *= 0.35;
    }
    turns_ = 0.1 * random_.Uniform();
    rate_ = random_.Between(5.2f, 5.9f);
    detune_ = kSharp + random_.Between(-2.5f, 2.5f);
  }

  /// Once per frame.
  double Next(double at) {
    const double in = at - event_.on;
    const double shape =
        Smooth((in - wait_) / grow_) * Smooth((event_.off - 0.02 - at) / 0.12);
    // Low-passed noise on the rate and on the pitch.
    wander_ += (0.5 * random_.Next() - wander_) * 0.004;
    drift_ += (3.0 * random_.Next() - drift_) * 0.002;
    const double slowed = Slowed(event_, in, 0.8, 1.4);
    turns_ += (rate_ + 5.0 * wander_ + 0.35 * std::min(in, 1.5)) *
              (1.0 - 0.38 * slowed) / kHandRate;
    const double wave = std::sin(2.0 * kPi * turns_) +
                        0.12 * std::sin(4.0 * kPi * turns_ + 0.6) - 0.15;
    return depth_ * shape * (1.0 - 0.4 * slowed) * wave + detune_ +
           6.0 * drift_;
  }

 private:
  // Cents.
  static constexpr double kDepth = 20.0;
  // Cents, for the pitch that the delays of the string lose.
  static constexpr double kSharp = 6.0;

  const Event& event_;
  Xorshift random_;
  /// Seconds.
  double wait_;
  double grow_;
  double depth_ = 0.0;
  double turns_;
  /// Hertz.
  double rate_;
  double detune_;
  double wander_ = 0.0;
  double drift_ = 0.0;
};

/// Dynamics within a note, from the note's level to that of the `next`, with a
/// swell on long notes.
double Dynamics(const Event& event, double next, double in) {
  const double share = in / event.lasts();
  const double loud = event.note->loud +
                      (next - event.note->loud) * Smooth((share - 0.55) / 0.45);
  const double bloom = 0.3 * std::min(1.0, event.lasts() / 1.3);
  const double arch =
      std::pow(std::sin(kPi * std::clamp(0.12 + 0.8 * share, 0.0, 1.0)), 1.5);
  const double swelled = loud * (1.0 - bloom + 1.5 * bloom * arch);
  // Expands the range around 0.55.
  const double wide = std::max(0.06, 0.55 + 1.5 * (swelled - 0.55));
  return wide * (1.0 - 0.45 * Slowed(event, in, 0.85, 1.2));
}

class Player {
 public:
  Player(std::span<const TuneNote> tune, std::span<const double> lean,
         double from, double to)
      : from_(from),
        to_(to),
        events_(Events(tune, lean)),
        // One more to interpolate to.
        hands_(static_cast<std::size_t>(std::ceil((to - from) * kHandRate)) +
               2) {}

  std::vector<BowingHands> Play() {
    for (std::size_t which = 0; which < kOpenStrings.size(); ++which) {
      Finger(which);
    }
    Bow();
    return std::move(hands_);
  }

 private:
  /// Can be outside of hands_.
  int Frame(double seconds) const {
    return static_cast<int>(std::floor((seconds - from_) * kHandRate));
  }

  bool Has(int frame) const { return frame >= 0 && frame < std::ssize(hands_); }

  void Hold(std::size_t which, int first, int end, const Touch& touch) {
    end = std::min(end, static_cast<int>(std::ssize(hands_)));
    for (int frame = std::max(first, 0); frame < end; ++frame) {
      hands_[frame].strings[which] = touch;
    }
  }

  void Finger(std::size_t which);
  Touch Stop(const Event& event, double from, double start, bool slides);
  void Bow();
  void Stroke(std::size_t first, std::size_t end, double direction);

  const double from_;
  const double to_;
  const std::vector<Event> events_;
  std::vector<BowingHands> hands_;
};

/// The left hand on one string.
void Player::Finger(std::size_t which) {
  const Touch open = {.hertz = static_cast<float>(Hertz(kOpenStrings[which]))};
  Hold(which, 0, static_cast<int>(hands_.size()), open);
  double last = Hertz(kOpenStrings[which]);
  std::optional<double> lifted;
  for (std::size_t i = 0; i < events_.size(); ++i) {
    const Event& event = events_[i];
    if (event.note->on_string != which) {
      continue;
    }
    const Event* const before = i > 0 ? &events_[i - 1] : nullptr;
    const bool slides =
        event.note->slide && before != nullptr && event.on - before->off < 0.5;
    // The finger moves ahead of the beat.
    const double start = event.on - (slides ? 0.11 : 0.012);
    if (lifted) {
      Hold(which, Frame(*lifted), Frame(start), open);
      lifted.reset();
    }
    if (start > to_) {
      return;
    }
    double from = last;
    if (slides && before->note->on_string == event.note->on_string) {
      from = before->hertz;
    } else if (slides) {
      // From a whole tone away, on the side of the note before.
      from = Hertz(event.note->midi +
                   (event.note->midi > before->note->midi ? -2 : 2));
    }
    const double until = event.off + kRelease;
    const bool stays = i + 1 < events_.size() &&
                       events_[i + 1].note->on_string == event.note->on_string;
    const double next = stays ? events_[i + 1].on : until;
    if (std::max(until, next) > from_) {
      const Touch touch = Stop(event, from, start, slides);
      Hold(which, Frame(until), Frame(next - 0.12), touch);
    }
    if (!stays) {
      lifted = until;
    }
    last = event.hertz;
  }
}

/// One note under a finger, which comes from the pitch `from` in Hz. Returns
/// the last frame of it.
Touch Player::Stop(const Event& event, double from, double start, bool slides) {
  const std::size_t which = event.note->on_string;
  const bool open = event.note->midi == kOpenStrings[which];
  Xorshift random(kFingerSeed + event.number);
  const double takes =
      slides ? random.Between(0.13f, 0.17f) : random.Between(0.012f, 0.022f);
  Vibrato vibrato(event, open, random);
  const int first = Frame(start);
  const int last = Frame(event.off + kRelease);
  Touch touch;
  if (Has(first - 1)) {
    touch = hands_[first - 1].strings[which];
  }
  for (int frame = first; frame <= last; ++frame) {
    const double at = from_ + frame / kHandRate;
    const double cents = vibrato.Next(at);
    const double share = Smooth((at - start) / takes);
    touch.hertz =
        static_cast<float>(from * std::pow(event.hertz / from, share) *
                           std::exp2(cents * share / 1200.0));
    touch.stopped = open && !slides
                        ? static_cast<float>(1.0 - share) * touch.stopped
                        : 1.0f;
    if (Has(frame)) {
      hands_[frame].strings[which] = touch;
    }
  }
  return touch;
}

/// The right hand. Strokes alternate between down-bow and up-bow.
void Player::Bow() {
  double direction = 1.0;
  for (std::size_t first = 0; first < events_.size();) {
    std::size_t end = first + 1;
    while (end < events_.size() && !events_[end].note->stroke &&
           Follows(events_[end - 1], events_[end])) {
      ++end;
    }
    if (events_[first].on < to_ && events_[end - 1].off + kLift > from_) {
      Stroke(first, end, direction);
    }
    direction = -direction;
    first = end;
  }
}

/// The notes [first, end) in one stroke. The speed goes through 0 between two
/// strokes, which reverses the bow.
///
///   speed   0 _/----------\_ 0
///             rise      fall
void Player::Stroke(std::size_t first, std::size_t end, double direction) {
  // Factors on the force that evens out the strings, from G to E.
  constexpr std::array<double, kOpenStrings.size()> kPress = {1.5525, 1.3225,
                                                              1.15, 0.989};
  // Seconds by which the bow turns ahead of the note.
  constexpr double kAhead = 0.004;
  const double from = events_[first].on;
  const double to = events_[end - 1].off;
  const bool follows = first > 0 && Follows(events_[first - 1], events_[first]);
  const bool goes_on =
      end < events_.size() && Follows(events_[end - 1], events_[end]);
  Xorshift random(kBowSeed + events_[first].number);
  const double rise = 0.032 * random.Between(0.8f, 1.3f);
  const double fall = 0.027 * random.Between(0.8f, 1.2f);
  // Low-passed noise on the speed and on the force.
  double sway = 0.0;
  double weight = 0.0;
  std::size_t now = first;
  const int last = Frame(goes_on ? to - kAhead : to + kLift);
  for (int frame = Frame(from - kAhead); frame < last; ++frame) {
    const double at = from_ + frame / kHandRate;
    while (now + 1 < end && at >= events_[now].off) {
      ++now;
    }
    const Event& event = events_[now];
    const Event* const before = now > first ? &events_[now - 1] : nullptr;
    const double in = at - event.on;
    sway += (random.Next() - sway) * 0.004;
    weight += (random.Next() - weight) * 0.006;
    if (!Has(frame)) {
      continue;
    }
    const double next =
        now + 1 < end ? events_[now + 1].note->loud : 0.82 * event.note->loud;
    const double loud = Dynamics(event, next, in);
    const double lean =
        before != nullptr
            ? before->lean + (event.lean - before->lean) * Smooth(in / 0.05)
            : event.lean;
    const double since = at - from;
    const double left = to - at;
    double speed =
        (0.06 + 0.3 * loud) * lean * (1.0 + 2.0 * sway) * Rise(since / rise) *
        (goes_on ? Rise(left / fall) : Smooth((left + kLift) / (kLift + 0.12)));
    double force =
        (0.18 + 0.75 * loud) * (0.35 + 0.65 * lean) * (1.0 + 1.6 * weight);
    // A new stroke bites, and a change of the bow is lighter.
    force *= (follows ? 0.55 + 0.45 * Smooth(since / 0.05)
                      : 0.7 + 0.3 * Smooth(since / 0.03)) *
             (1.0 + 0.3 * Bump((since - 0.05) / 0.035));
    force *= goes_on ? 0.55 + 0.45 * Smooth(left / 0.045)
                     : Smooth((left + 0.05) / 0.1);
    if (event.note->slide && before != nullptr) {
      const double slide = Bump((in + 0.03) / 0.08);
      speed *= 1.0 - 0.25 * slide;
      force *= 1.0 - 0.3 * slide;
    }
    BowingHands& hands = hands_[frame];
    hands.speed = static_cast<float>(direction * speed);
    // A louder note is bowed closer to the bridge.
    hands.beta = static_cast<float>(0.118 - 0.034 * loud + 0.006 * sway);
    hands.rough = static_cast<float>(1.0 + 1.2 * Bump(since / 0.05) +
                                     (goes_on ? 0.6 * Bump(left / 0.03) : 0.0));
    const auto press = [&](const TuneNote& note, double share) {
      hands.strings[note.on_string].force =
          static_cast<float>(share * force * kPress[note.on_string]);
    };
    // Both strings sound as a slur crosses from one to the other.
    const bool crosses = before != nullptr && in < kCross &&
                         before->note->on_string != event.note->on_string;
    const double share = crosses ? Smooth(in / kCross) : 1.0;
    if (crosses) {
      press(*before->note, 1.0 - share);
    }
    press(*event.note, share);
  }
}

}  // namespace

double Hertz(double midi) { return 440.0 * std::exp2((midi - 69.0) / 12.0); }

std::vector<BowingHands> Perform(std::span<const TuneNote> tune,
                                 std::span<const double> lean, double from,
                                 double to) {
  return Player(tune, lean, from, to).Play();
}

}  // namespace nanommo
