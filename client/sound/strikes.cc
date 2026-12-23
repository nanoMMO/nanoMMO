#include "client/sound/strikes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <numbers>
#include <optional>
#include <vector>

#include "client/sound/layers.h"
#include "client/sound/quake.h"

namespace nanommo {

namespace {

using skills::Fx;

/// How an arm swings and hits. The gains go from 0 to about 1.
struct Make {
  /// Where its rush of air starts and peaks, in hertz.
  float low;
  float high;
  /// How long the rush takes, in seconds.
  float swing;
  float shing;
  float slice;
  float clang;
  float steel_hertz;
  float thump;
  float thump_hertz;
  /// Of wood, in the haft.
  float knock;
};

// Indexed by Arm. Bare hands use the first.
constexpr std::array<Make, 6> kMakes = {{
    {.low = 480.0f,
     .high = 3100.0f,
     .swing = 0.2f,
     .shing = 0.3f,
     .slice = 0.8f,
     .clang = 0.8f,
     .steel_hertz = 1180.0f,
     .thump = 0.9f,
     .thump_hertz = 160.0f,
     .knock = 0.0f},
    {.low = 260.0f,
     .high = 2300.0f,
     .swing = 0.3f,
     .shing = 0.26f,
     .slice = 0.8f,
     .clang = 0.85f,
     .steel_hertz = 820.0f,
     .thump = 1.15f,
     .thump_hertz = 140.0f,
     .knock = 0.0f},
    {.low = 750.0f,
     .high = 4300.0f,
     .swing = 0.16f,
     .shing = 0.16f,
     .slice = 0.6f,
     .clang = 0.4f,
     .steel_hertz = 1500.0f,
     .thump = 0.75f,
     .thump_hertz = 170.0f,
     .knock = 0.6f},
    {.low = 320.0f,
     .high = 2100.0f,
     .swing = 0.26f,
     .shing = 0.1f,
     .slice = 0.7f,
     .clang = 0.6f,
     .steel_hertz = 680.0f,
     .thump = 1.1f,
     .thump_hertz = 150.0f,
     .knock = 0.4f},
    {.low = 200.0f,
     .high = 1300.0f,
     .swing = 0.3f,
     .shing = 0.0f,
     .slice = 0.15f,
     .clang = 0.6f,
     .steel_hertz = 480.0f,
     .thump = 1.4f,
     .thump_hertz = 130.0f,
     .knock = 0.3f},
    {.low = 380.0f,
     .high = 2000.0f,
     .swing = 0.22f,
     .shing = 0.0f,
     .slice = 0.1f,
     .clang = 0.3f,
     .steel_hertz = 1900.0f,
     .thump = 0.9f,
     .thump_hertz = 150.0f,
     .knock = 1.1f},
}};

const Make& MakeOf(Arm arm) {
  return kMakes[arm == Arm::kFist ? 0 : static_cast<std::size_t>(arm)];
}

float Time(uint32_t ms) { return static_cast<float>(ms) / 1000.0f; }

float Semitones(float steps) { return std::exp2(steps / 12.0f); }

// The gap ahead of the main blow, in seconds.
constexpr float kGap = 0.03f;

// The seconds between the cuts of one SLASH.
constexpr float kFlurry = 0.05f;

// Within these seconds of each other, two fx are of one blow.
constexpr float kTogether = 0.045f;

// How much higher the last cut of a run is than its first, in semitones.
constexpr float kClimb = 5.0f;

// The size in meters of the hardest shake.
constexpr float kHardest = 0.3f;

// Spikes and shards with a higher Coldness() are ice.
constexpr float kIce = 0.2f;

struct Cut {
  float at = 0.0f;
  /// From 0 to 1 through its run.
  float order = 0.0f;
  bool last = false;
  /// Index of the closest hit of the skill.
  std::size_t beat = 0;
};

/// Seconds from the start of a skill to each of its hits, by the fx for a
/// weapon skill.
std::vector<float> BeatTimes(const skills::Skill& skill) {
  std::vector<float> times;
  for (const skills::Blow& blow : skill.effect().blows()) {
    times.push_back(Time(blow.at_ms()));
  }
  if (times.empty()) {
    times.push_back(Time(skill.effect().hit_ms()));
  }
  return times;
}

bool Hurts(const skills::Skill& skill) {
  return skill.effect().weapon() || skill.effect().damage() > 0;
}

bool OfEarth(const Fx& fx) {
  return (fx.kind() == Fx::SPIKES || fx.kind() == Fx::SHARDS) &&
         Coldness(fx.color()) <= kIce;
}

bool StartsSharp(Fx::Kind kind) {
  switch (kind) {
    case Fx::SLASH:
    case Fx::SPARKS:
    case Fx::RING:
    case Fx::SPIKES:
    case Fx::BOLT:
    case Fx::FLASH:
      return true;
    default:
      return false;
  }
}

/// Part of a skill sound with one start time.
struct Phrase {
  /// Seconds from the start of the skill.
  float at = 0.0f;
  Samples dry;
  /// Reverb send.
  Samples wet;
  /// Cutoff time, for the gap ahead of the main blow.
  float until = std::numeric_limits<float>::infinity();
  /// Reverb time in seconds.
  float room = 0.0f;
};

/// Composes a skill sound from its fx.
class Composer {
 public:
  Composer(const skills::Skill& skill, const Manner& manner, uint32_t seed)
      : skill_(skill),
        manner_(manner),
        make_(MakeOf(manner.arm)),
        hurts_(Hurts(skill)),
        splits_(Bladed(skill)),
        hits_(BeatTimes(skill).size()),
        noise_(seed) {
    for (const Fx& fx : skill.look().fx()) {
      if (fx.kind() == Fx::SHAKE && hurts_) {
        main_ = Time(fx.from_ms());
        heft_ = std::clamp(fx.size() / kHardest, 0.0f, 1.0f);
      }
    }
    quakes_ = main_ && heft_ >= 1.0f &&
              std::ranges::any_of(skill.look().fx(), OfEarth);
    if (main_) {
      opens_ = *main_;
      for (const Fx& fx : skill.look().fx()) {
        const float at = Time(fx.from_ms());
        if (at > *main_ - kTogether && StartsSharp(fx.kind())) {
          opens_ = std::min(opens_, at);
        }
      }
    }
    FindCuts();
  }

  void Compose() {
    for (const Fx& fx : skill_.look().fx()) {
      if (fx.at() != Fx::TARGET || manner_.target) {
        Add(fx);
      }
    }
    for (const Cut& cut : cuts_) {
      layer_ = splits_ ? &hits_[cut.beat] : &cast_;
      AddCut(cut);
    }
    layer_ = &cast_;
    if (main_) {
      AddMain();
    }
    Finish();
  }

  std::vector<Phrase> Cast() const { return Listed(cast_, 0.0f); }

  /// From the first cut of the hit.
  std::vector<Phrase> Hit(std::size_t beat) const {
    const auto cut = std::ranges::find(cuts_, beat, &Cut::beat);
    return splits_ && cut != cuts_.end() ? Listed(hits_[beat], cut->at)
                                         : std::vector<Phrase>();
  }

  /// Time of the first cut in the fx, 0 without one.
  float FirstCut() const { return cuts_.empty() ? 0.0f : cuts_.front().at; }

 private:
  /// By the sample they start at.
  using Layer = std::map<int, Phrase>;

  static std::vector<Phrase> Listed(const Layer& layer, float from);

  Phrase& At(float seconds) {
    Phrase& phrase = (*layer_)[SamplesIn(seconds)];
    phrase.at = seconds;
    return phrase;
  }

  void Dry(float at, const Samples& sound, float gain) {
    Mix(At(at).dry, sound, 0.0f, gain);
  }

  /// With `sent` of it to the room as well.
  void Both(float at, const Samples& sound, float gain, float sent) {
    Phrase& phrase = At(at);
    Mix(phrase.dry, sound, 0.0f, gain);
    Mix(phrase.wet, sound, 0.0f, gain * sent);
  }

  void FindCuts();
  /// Layer for what sounds with a cut close to `at`.
  Layer* LayerAt(float at);
  /// The first blow within `seconds` of `at`.
  bool BlowNear(float at, float seconds) const;
  void Add(const Fx& fx);
  void AddCut(const Cut& cut);
  void AddMain();
  void AddTrail(const Fx& fx);
  void AddSparks(const Fx& fx);
  void AddRush(const Fx& fx);
  void AddCharge(const Fx& fx);
  void AddGlow(const Fx& fx);
  void AddMotes(const Fx& fx);
  void AddShards(const Fx& fx);
  void AddSpikes(const Fx& fx);
  void AddBolt(const Fx& fx);
  void AddWave(const Fx& fx);
  void AddSplash(const Fx& fx);
  float LoudnessAimed() const;
  void Finish();

  const skills::Skill& skill_;
  const Manner manner_;
  const Make& make_;
  const bool hurts_;
  /// Whether the hits have layers apart from the cast.
  const bool splits_;
  Layer cast_;
  std::vector<Layer> hits_;
  Layer* layer_ = &cast_;
  Noise noise_;
  std::vector<Cut> cuts_;
  /// The blow that shakes the camera, and how hard, from 0 to 1.
  std::optional<float> main_;
  /// When the first of that blow's sharp fx starts.
  float opens_ = 0.0f;
  float heft_ = 0.0f;
  /// Whether that blow breaks the ground.
  bool quakes_ = false;
};

// A SLASH is a cut, and so is a blow or the shake where there's none close by.
void Composer::FindCuts() {
  if (!hurts_) {
    return;
  }
  std::vector<float> times;
  for (const Fx& fx : skill_.look().fx()) {
    if (fx.kind() == Fx::SLASH) {
      for (uint32_t i = 0; i < std::clamp(fx.count(), 1u, 8u); ++i) {
        times.push_back(Time(fx.from_ms()) + kFlurry * static_cast<float>(i));
      }
    }
  }
  std::vector<float> blows;
  for (const skills::Blow& blow : skill_.effect().blows()) {
    blows.push_back(Time(blow.at_ms()));
  }
  if (main_ && !(times.empty() && blows.empty())) {
    blows.push_back(*main_);
  }
  for (const float blow : blows) {
    if (std::ranges::none_of(times, [&](float time) {
          return std::abs(time - blow) < kTogether;
        })) {
      times.push_back(blow);
    }
  }
  std::ranges::sort(times);
  const auto count = static_cast<float>(times.size());
  // A swing goes on into the next, so its one cut isn't the last.
  const bool swing = skill_.effect().weapon();
  const std::vector<float> beats = BeatTimes(skill_);
  for (std::size_t i = 0; i < times.size(); ++i) {
    // Those past the shake are its echoes.
    const bool last = main_ ? std::abs(times[i] - *main_) < kTogether
                            : i + 1 == times.size() && (count > 1.0f || !swing);
    cuts_.push_back(
        {.at = times[i],
         .order = count > 1.0f ? static_cast<float>(i) / (count - 1.0f)
                               : manner_.run,
         .last = last,
         .beat = static_cast<std::size_t>(
             std::ranges::min_element(
                 beats, {},
                 [&](float beat) { return std::abs(beat - times[i]); }) -
             beats.begin())});
  }
}

Composer::Layer* Composer::LayerAt(float at) {
  if (splits_) {
    for (const Cut& cut : cuts_) {
      if (std::abs(cut.at - at) <= kTogether) {
        return &hits_[cut.beat];
      }
    }
  }
  return &cast_;
}

bool Composer::BlowNear(float at, float seconds) const {
  if (main_ && std::abs(*main_ - at) <= seconds) {
    return true;
  }
  return std::ranges::any_of(
      cuts_, [&](const Cut& cut) { return std::abs(cut.at - at) <= seconds; });
}

void Composer::Add(const Fx& fx) {
  const float at = Time(fx.from_ms());
  const float span = Time(fx.for_ms());
  switch (fx.kind()) {
    case Fx::TRAIL:
      AddTrail(fx);
      break;
    case Fx::GLOW:
      AddGlow(fx);
      break;
    case Fx::RING:
      AddRush(fx);
      break;
    case Fx::SPARKS:
      AddSparks(fx);
      break;
    case Fx::MOTES:
      AddMotes(fx);
      break;
    case Fx::SHARDS:
      AddShards(fx);
      break;
    case Fx::SPIKES:
      AddSpikes(fx);
      break;
    case Fx::BOLT:
      AddBolt(fx);
      break;
    case Fx::WAVE:
      AddWave(fx);
      break;
    case Fx::EDGE:
      AddCharge(fx);
      break;
    case Fx::GHOSTS:
      Dry(at, Swish(noise_, span + 0.1f, 300.0f, 4200.0f, 0.4f), 0.45f);
      break;
    case Fx::GLYPH:
      // The point of the blade, scratching the letter into the air.
      Both(at,
           Hiss(noise_, 0.8f * span, 6500.0f, 1.5f, Pass::kBand, 0.05f,
                0.3f * span),
           0.12f, 0.5f);
      break;
    case Fx::FLASH:
      Both(at, Hiss(noise_, 0.06f, 5500.0f, 0.7f, Pass::kHigh, 0.0003f, 0.008f),
           0.45f, 0.8f);
      break;
    case Fx::SPLASH:
      AddSplash(fx);
      break;
    default:
      break;
  }
}

// A swing's rush of air ends as its blow lands, which leaves the blow room.
void Composer::AddTrail(const Fx& fx) {
  const float from = Time(fx.from_ms());
  const float span = Time(fx.for_ms());
  if (!hurts_) {
    Samples whoosh = Whoosh(noise_, span + 0.1f, 300.0f, 2000.0f, 0.4f);
    Normalize(whoosh, 0.5f);
    Dry(from, whoosh, 1.0f);
    return;
  }
  constexpr float kLate = 0.06f;
  std::vector<Cut> ends;
  for (const Cut& cut : cuts_) {
    if (cut.at > from && cut.at < from + span + kLate) {
      ends.push_back(cut);
    }
  }
  if (ends.empty()) {
    ends.push_back({.at = from + span, .order = manner_.run, .last = true});
  }
  float free = 0.0f;
  for (const Cut& end : ends) {
    const float length =
        std::clamp(std::max(make_.swing, std::min(end.at - from, 0.3f)), 0.05f,
                   std::max(end.at - free, 0.05f));
    const float start = std::max(end.at - length, 0.0f);
    const float high = Semitones(kClimb * end.order);
    Samples swish =
        Swish(noise_, length, make_.low * high, make_.high * high, 0.72f);
    Normalize(swish, 1.0f);
    Both(start, swish, 0.42f + 0.1f * end.order, 0.15f);
    if (make_.shing > 0.0f) {
      // From the swing's peak on, as the edge comes round.
      Both(start + 0.6f * length, Shing(noise_, end.last ? 0.5f : 0.25f, high),
           0.45f * make_.shing, 0.6f);
    }
    free = end.at;
  }
}

void Composer::AddCut(const Cut& cut) {
  const float high = Semitones(kClimb * cut.order);
  const float weight = cut.last ? 1.0f : 0.55f + 0.15f * cut.order;
  const float sent = cut.last ? 0.8f : 0.3f;
  const float ring =
      cut.last ? 0.17f + 0.08f * heft_ : 0.08f + 0.03f * cut.order;
  const float at = cut.at;
  At(at).room = cut.last ? 0.55f + 0.3f * heft_ : 0.35f;
  if (!manner_.target) {
    // Through the air alone.
    Both(at, Shing(noise_, cut.last ? 0.6f : 0.3f, high), 0.5f * make_.shing,
         0.8f);
    return;
  }
  Both(at, Hiss(noise_, 0.012f, 2200.0f, 0.7f, Pass::kHigh, 0.0002f, 0.0016f),
       0.6f * weight, sent);
  if (quakes_ && cut.last) {
    Both(at, Slice(noise_, 0.13f, 2900.0f, 550.0f), 0.5f, 0.2f);
    return;
  }
  if (make_.clang > 0.0f) {
    Both(at, Clang(noise_, make_.steel_hertz * high, ring),
         make_.clang * weight * (cut.last ? 1.2f : 0.9f), sent);
  }
  if (cut.last && make_.shing > 0.0f) {
    Both(at, Shing(noise_, 0.8f, 1.0f), 0.5f * make_.shing, sent);
  }
  if (make_.slice > 0.0f) {
    Both(at,
         Slice(noise_, cut.last ? 0.2f : 0.13f, 2900.0f * high, 550.0f * high),
         1.3f * make_.slice * weight, sent);
  }
  if (make_.knock > 0.0f) {
    Samples knock;
    for (const float hertz : {410.0f, 930.0f, 1480.0f}) {
      AddNote(knock, 0.0f,
              {.hertz = hertz * noise_.Between(0.95f, 1.05f),
               .decay = 9.0f / hertz,
               .gain = 0.5f});
    }
    Both(at, knock, make_.knock * weight, 0.4f);
  }
  Both(at,
       Hiss(noise_, 0.3f, 1.9f * make_.thump_hertz, 0.8f, Pass::kBand, 0.001f,
            cut.last ? 0.065f : 0.04f),
       1.9f * make_.thump * weight, 0.3f);
  if (!main_ || !cut.last) {
    // The main blow has a deeper one.
    Dry(at,
        Thump(make_.thump_hertz, 50.0f, 0.12f, cut.last ? 0.06f : 0.036f, 2.5f),
        0.5f * make_.thump * weight);
  }
}

// The blow that shakes the camera. The air rushes in, stops, and bursts.
void Composer::AddMain() {
  const float at = *main_;
  float before = 0.0f;
  for (const Cut& cut : cuts_) {
    if (cut.at < opens_ - kGap) {
      before = std::max(before, cut.at);
    }
  }
  const float length =
      std::min(0.16f + 0.24f * heft_, opens_ - kGap - before - 0.03f);
  if (length > 0.08f) {
    Both(opens_ - kGap - length, Intake(noise_, length, 1.0f),
         0.3f + 0.2f * heft_, 0.1f);
  }
  // A skill that shakes the ground does so on a miss as well.
  layer_ = skill_.effect().weapon() ? LayerAt(at) : &cast_;
  if (quakes_) {
    At(at).room = 0.55f;
    Both(at, Quake(noise_), 1.0f, 0.2f);
    layer_ = &cast_;
    return;
  }
  At(at).room = 0.5f + 0.4f * heft_;
  Dry(at, Thump(make_.thump_hertz, 38.0f, 0.2f, 0.06f + 0.1f * heft_, 2.5f),
      (0.4f + 0.4f * heft_) * make_.thump);
  Both(at,
       Hiss(noise_, 0.5f, 800.0f, 0.5f, Pass::kBand, 0.001f,
            0.05f + 0.03f * heft_),
       1.1f + 0.7f * heft_, 0.9f);
  Both(at, Hiss(noise_, 0.6f, 240.0f, 0.7f, Pass::kBand, 0.002f, 0.08f),
       0.8f + 0.8f * heft_, 0.4f);
  layer_ = &cast_;
}

// Small bright bits, and the blow too where a spell lands without a cut.
void Composer::AddSparks(const Fx& fx) {
  const float at = Time(fx.from_ms());
  layer_ = fx.at() == Fx::TARGET ? LayerAt(at) : &cast_;
  const float span = Time(fx.for_ms());
  if (fx.at() == Fx::TARGET && !BlowNear(at, kTogether)) {
    At(at).room = 0.5f;
    Both(at, Hiss(noise_, 0.02f, 1800.0f, 0.7f, Pass::kHigh, 0.0002f, 0.003f),
         0.7f, 0.4f);
    Both(at, Hiss(noise_, 0.2f, 1100.0f, 0.7f, Pass::kBand, 0.001f, 0.035f),
         0.7f, 0.6f);
    Dry(at, Thump(150.0f, 48.0f, 0.12f, 0.07f, 2.5f), 0.6f);
  }
  Samples spray;
  const int sparks = std::min(static_cast<int>(fx.count()), 14);
  for (int i = 0; i < sparks; ++i) {
    AddNote(spray, 0.5f * span * noise_.Uniform() * noise_.Uniform(),
            {.hertz = noise_.Between(5200.0f, 10500.0f),
             .decay = noise_.Between(0.006f, 0.022f),
             .gain = noise_.Between(0.3f, 1.0f)});
  }
  Both(at, spray, 0.1f, 0.8f);
  layer_ = &cast_;
}

// A wave of air along the ground, on top of the blow that sends it out.
void Composer::AddRush(const Fx& fx) {
  const float at = Time(fx.from_ms());
  const float span = std::min(Time(fx.for_ms()), 0.6f);
  const float size = fx.size() > 0.0f ? fx.size() : 1.0f;
  Samples rush(SamplesIn(span));
  Filter filter;
  for (std::size_t i = 0; i < rush.size(); ++i) {
    const float t = Seconds(i);
    rush[i] =
        filter.Run(noise_.Next(), 1800.0f * std::pow(0.1f, t / span), 0.8f)
            .band *
        Envelope(t, 0.02f, 0.3f * span);
  }
  FadeOut(rush);
  Both(at, rush, 0.4f, 0.4f);
  if (fx.at() == Fx::TARGET && cuts_.empty()) {
    // A body blow, as from a boot.
    Both(at, Hiss(noise_, 0.2f, 330.0f, 0.9f, Pass::kBand, 0.001f, 0.035f),
         1.6f, 0.3f);
    Both(at, Hiss(noise_, 0.08f, 1500.0f, 0.8f, Pass::kBand, 0.0005f, 0.012f),
         1.2f, 0.4f);
  }
  if (!BlowNear(at, kTogether)) {
    const float low = std::clamp(75.0f / std::sqrt(size), 38.0f, 70.0f);
    Dry(at, Thump(2.6f * low, low, 0.12f, 0.06f, 2.2f), 0.6f);
  }
}

// A blade that's lit sings, louder and higher until the blow.
void Composer::AddCharge(const Fx& fx) {
  const float at = Time(fx.from_ms());
  float end = at + Time(fx.for_ms());
  if (main_ && *main_ > at) {
    end = *main_;
  } else if (!cuts_.empty() && cuts_.back().at > at) {
    end = cuts_.back().at;
  }
  const float span = end - at;
  const float note = 880.0f * std::exp2(Coldness(fx.color()));
  Samples sing(SamplesIn(span + 0.05f));
  std::array<Oscillator, 4> voices;
  constexpr std::array<float, 4> kRatios = {1.0f, 1.006f, 1.498f, 2.52f};
  constexpr std::array<float, 4> kGains = {0.5f, 0.5f, 0.35f, 0.2f};
  for (std::size_t i = 0; i < sing.size(); ++i) {
    const float t = Seconds(i) / span;
    const float hertz = note * std::exp2(0.4f * t * t);
    float sum = 0.0f;
    for (std::size_t v = 0; v < voices.size(); ++v) {
      sum += kGains[v] * voices[v].Next(hertz * kRatios[v]);
    }
    const float shimmer =
        0.75f +
        0.25f * std::sin(2.0f * std::numbers::pi_v<float> * 11.0f * t * span);
    sing[i] = sum * shimmer * std::min(4.0f * t, 1.0f) * (0.25f + 0.75f * t);
  }
  FadeOut(sing);
  Both(at, sing, 0.09f, 0.8f);
}

void Composer::AddGlow(const Fx& fx) {
  const float span = Time(fx.for_ms());
  const float note = 220.0f * std::exp2(Coldness(fx.color()));
  Samples chord;
  for (const float ratio : {1.0f, 1.004f, 1.5f, 1.503f, 2.0f, 2.005f}) {
    AddNote(chord, 0.0f,
            {.hertz = note * ratio,
             .decay = 0.25f * span,
             .gain = 0.2f,
             .attack = 0.4f * span});
  }
  Both(Time(fx.from_ms()), chord, hurts_ ? 0.12f : 0.25f, 0.5f);
}

void Composer::AddMotes(const Fx& fx) {
  // A scale whose notes don't clash.
  constexpr std::array<float, 6> kScale = {
      1.0f, 9.0f / 8.0f, 5.0f / 4.0f, 3.0f / 2.0f, 5.0f / 3.0f, 2.0f};
  const float span = Time(fx.for_ms());
  const float note = 880.0f * std::exp2(Coldness(fx.color()));
  Samples motes;
  for (uint32_t i = 0; i < std::min(fx.count(), 32u); ++i) {
    const auto step = static_cast<std::size_t>(noise_.Uniform() * 5.99f);
    AddNote(motes, 0.8f * span * std::pow(noise_.Uniform(), 0.7f),
            {.hertz = note * kScale[step],
             .decay = 0.11f,
             .gain = 0.2f,
             .attack = 0.004f});
  }
  Both(Time(fx.from_ms()), motes, hurts_ ? 0.22f : 0.5f, 0.6f);
}

void Composer::AddShards(const Fx& fx) {
  const float at = Time(fx.from_ms());
  const float span = Time(fx.for_ms());
  if (OfEarth(fx)) {
    Both(at, Debris(noise_, span, 6 * static_cast<int>(fx.count())), 0.4f,
         0.3f);
    return;
  }
  Samples shards;
  for (uint32_t i = 0; i < std::min(fx.count(), 32u); ++i) {
    const float lands = span * noise_.Between(0.05f, 0.9f);
    // Those that land late come from higher up, and are smaller.
    const float gain = noise_.Between(0.4f, 1.0f) * (1.2f - lands / span);
    const float hertz = noise_.Between(4200.0f, 9500.0f);
    AddNote(shards, lands, {.hertz = hertz, .decay = 0.04f, .gain = gain});
  }
  Both(at, shards, 0.12f, 0.5f);
}

void Composer::AddSpikes(const Fx& fx) {
  const float at = Time(fx.from_ms());
  const float span = Time(fx.for_ms());
  Dry(at,
      Hiss(noise_, std::min(span, 1.2f), 95.0f, 0.7f, Pass::kLow, 0.05f,
           0.25f * span),
      quakes_ ? 0.6f : 1.6f);
  if (OfEarth(fx)) {
    Both(at, Debris(noise_, 0.7f * span, 8 * static_cast<int>(fx.count())),
         0.4f, 0.3f);
    return;
  }
  Samples cracks;
  Samples glass;
  const uint32_t spikes = std::clamp(fx.count(), 1u, 24u);
  for (uint32_t i = 0; i < spikes; ++i) {
    // They come up faster than they'd land one by one, and thin out.
    const float order = static_cast<float>(i) / static_cast<float>(spikes);
    const float up = 0.35f * span * order * order + noise_.Between(0.0f, 0.02f);
    const float gain = 1.0f - 0.6f * order;
    const float knock = noise_.Between(170.0f, 420.0f);
    AddNote(cracks, up, {.hertz = knock, .decay = 0.02f, .gain = gain});
    AddNote(cracks, up,
            {.hertz = 3.1f * knock, .decay = 0.007f, .gain = 0.7f * gain});
    Mix(cracks, Click(noise_, 1900.0f), up, 0.5f * gain);
    const float hertz = noise_.Between(1700.0f, 2600.0f);
    for (const float ratio : {1.0f, 2.76f, 4.1f}) {
      AddNote(glass, up,
              {.hertz = hertz * ratio,
               .decay = 0.09f / ratio,
               .gain = 0.5f * gain});
    }
  }
  Both(at, cracks, 0.38f, 0.4f);
  Both(at, glass, 0.2f, 0.7f);
}

void Composer::AddBolt(const Fx& fx) {
  const float at = Time(fx.from_ms());
  const float span = Time(fx.for_ms());
  At(at).room = 0.8f;
  Samples crack;
  // A few strokes down the same path, faster than the ear tells apart.
  float stroke = 0.0f;
  for (int i = 0; i < 5; ++i) {
    Mix(crack, Hiss(noise_, 0.05f, 1500.0f, 0.6f, Pass::kHigh, 0.0002f, 0.005f),
        stroke, 1.0f - 0.15f * static_cast<float>(i));
    stroke += noise_.Between(0.006f, 0.02f);
  }
  Both(at, crack, 0.8f, 0.5f);
  Samples buzz(SamplesIn(span));
  Filter high;
  Filter low;
  float phase = 0.0f;
  float hertz = 100.0f;
  float level = 1.0f;
  int jump = 0;
  for (std::size_t i = 0; i < buzz.size(); ++i) {
    if (--jump <= 0) {
      jump = SamplesIn(noise_.Between(0.006f, 0.022f));
      hertz = noise_.Between(55.0f, 190.0f);
      level = noise_.Between(0.15f, 1.0f);
    }
    phase += hertz / kRate;
    phase -= std::floor(phase);
    // A sawtooth, for its overtones, between 500 hertz and 3,800.
    const float raw = 2.0f * phase - 1.0f + 0.5f * noise_.Next();
    buzz[i] = low.Run(high.Run(raw, 500.0f).high, 3800.0f).low * level *
              Envelope(Seconds(i), 0.003f, 0.5f * span);
  }
  FadeOut(buzz);
  Both(at, buzz, 0.4f, 0.3f);
  if (fx.at() == Fx::TARGET) {
    Dry(at + 0.02f, Hiss(noise_, 1.2f, 130.0f, 0.7f, Pass::kLow, 0.03f, 0.3f),
        1.8f);
  }
}

// A crescent of fire roars, and one of light hums past.
void Composer::AddWave(const Fx& fx) {
  const float at = Time(fx.from_ms());
  const float span = Time(fx.for_ms()) + 0.2f;
  const bool fire = Coldness(fx.color()) < -0.2f;
  Samples wave(SamplesIn(span));
  Filter filter;
  float flutter = 1.0f;
  float toward = 1.0f;
  int next = 0;
  for (std::size_t i = 0; i < wave.size(); ++i) {
    const float swell = Swell(Seconds(i) / span, 0.25f);
    if (--next <= 0) {
      next = SamplesIn(noise_.Between(0.02f, 0.06f));
      toward = noise_.Between(fire ? 0.35f : 0.8f, 1.0f);
    }
    flutter += 0.004f * (toward - flutter);
    const Filter::Out out =
        filter.Run(noise_.Next(),
                   fire ? 250.0f + 1500.0f * swell : 200.0f + 1300.0f * swell,
                   fire ? 0.7f : 2.5f);
    wave[i] = (fire ? out.low : out.band / 1.5f) * swell * flutter;
  }
  Both(at, wave, fire ? 1.8f : 0.7f, 0.3f);
  if (fire) {
    Dry(at, Crackle(noise_, span, 90.0f, 1700.0f, 2.0f, 0.05f, 0.5f * span),
        0.6f);
  }
}

void Composer::AddSplash(const Fx& fx) {
  const float span = Time(fx.for_ms());
  const float plop = 600.0f / std::sqrt(fx.size() > 0.0f ? fx.size() : 1.0f);
  Samples splash = Tone(0.15f, plop, 2.5f * plop, 0.001f, 0.05f);
  Mix(splash,
      Hiss(noise_, span + 0.2f, 1800.0f, 0.8f, Pass::kBand, 0.004f,
           0.2f * span),
      0.0f, 0.9f);
  for (uint32_t i = 0; i < std::min(fx.count(), 16u); ++i) {
    const float at = span * noise_.Between(0.25f, 0.9f);
    const float hertz = noise_.Between(900.0f, 2400.0f);
    Mix(splash, Tone(0.06f, hertz, 1.8f * hertz, 0.0005f, 0.012f), at, 0.35f);
  }
  Normalize(splash, 0.5f);
  Dry(Time(fx.from_ms()), splash, 1.0f);
}

// In LUFS. A swing is under a skill, as we hear far more of them.
float Composer::LoudnessAimed() const {
  constexpr float kSwing = -13.3f;
  constexpr float kSkill = -9.7f;
  return skill_.effect().weapon() ? kSwing + 2.5f * manner_.run
                                  : kSkill + heft_;
}

std::vector<Phrase> Composer::Listed(const Layer& layer, float from) {
  std::vector<Phrase> phrases;
  phrases.reserve(layer.size());
  for (const auto& [sample, phrase] : layer) {
    phrases.push_back(phrase);
    // Sparks may start up to kTogether ahead of the cut.
    phrases.back().at = std::max(phrase.at - from, 0.0f);
    phrases.back().until -= from;
  }
  return phrases;
}

// The gain is that of the whole skill, with its hits.
void Composer::Finish() {
  std::vector<Phrase*> phrases;
  for (auto& [sample, phrase] : cast_) {
    phrases.push_back(&phrase);
  }
  for (Layer& hit : hits_) {
    for (auto& [sample, phrase] : hit) {
      phrases.push_back(&phrase);
    }
  }
  for (Phrase* phrase : phrases) {
    if (main_ && phrase->at < *main_ - kTogether) {
      phrase->until = opens_ - kGap;
      Hush(phrase->dry, phrase->until - phrase->at);
    }
  }
  if (!hurts_) {
    return;
  }
  // The limiter takes some off again, which the second time makes up for.
  float gain = 1.0f;
  for (int time = 0; time < 2; ++time) {
    Samples all;
    for (const Phrase* phrase : phrases) {
      Mix(all, phrase->dry, phrase->at, gain);
      // Louder in a room that takes longer to go quiet.
      Mix(all, phrase->wet, phrase->at,
          0.75f * phrase->room * phrase->room * gain);
    }
    if (time > 0) {
      Limit(all);
    }
    gain *= std::pow(10.0f, (LoudnessAimed() - Loudness(all)) / 20.0f);
  }
  for (Phrase* phrase : phrases) {
    for (float& sample : phrase->dry) {
      sample *= gain;
    }
    for (float& sample : phrase->wet) {
      sample *= gain;
    }
  }
}

// Up to where it's 60 decibels down for good.
std::size_t LengthHeard(const Samples& samples) {
  constexpr float kFaint = 0.001f;
  std::size_t length = samples.size();
  while (length > 0 && std::abs(samples[length - 1]) < kFaint) {
    --length;
  }
  return length;
}

void MixIn(Stereo& mix, const Stereo& sound) {
  Mix(mix.left, sound.left, 0.0f);
  Mix(mix.right, sound.right, 0.0f);
}

Stereo Together(const std::vector<Phrase>& phrases) {
  Stereo all;
  // Grouped by cutoff, which applies to the reverb as well.
  std::map<float, std::vector<const Phrase*>> groups;
  for (const Phrase& phrase : phrases) {
    groups[phrase.until].push_back(&phrase);
  }
  for (const auto& [until, group] : groups) {
    Samples dry;
    Samples wet;
    float room = 0.3f;
    for (const Phrase* phrase : group) {
      Mix(dry, phrase->dry, phrase->at);
      Mix(wet, phrase->wet, phrase->at);
      room = std::max(room, phrase->room);
    }
    Stereo part;
    if (!wet.empty()) {
      part = Room(wet, room);
    }
    Mix(part.left, dry, 0.0f);
    Mix(part.right, dry, 0.0f);
    if (std::isfinite(until)) {
      Hush(part.left, until);
      Hush(part.right, until);
    }
    MixIn(all, part);
  }
  const std::size_t length =
      std::max(LengthHeard(all.left), LengthHeard(all.right));
  for (Samples* side : {&all.left, &all.right}) {
    side->resize(length, 0.0f);
    Limit(*side);
    FadeOut(*side);
  }
  return all;
}

}  // namespace

float Coldness(uint32_t color) {
  const float red = static_cast<float>((color >> 24) & 0xff) / 255.0f;
  const float blue = static_cast<float>((color >> 8) & 0xff) / 255.0f;
  return blue - red;
}

bool Bladed(const skills::Skill& skill) {
  const auto has = [&](Fx::Kind kind) {
    return std::ranges::contains(skill.look().fx(), kind, &Fx::kind);
  };
  return skill.effect().weapon() ||
         (Hurts(skill) &&
          (has(Fx::SLASH) ||
           (has(Fx::TRAIL) && skill.effect().blows_size() > 0)));
}

Stereo CastSound(const skills::Skill& skill, const Manner& manner,
                 uint32_t seed) {
  Composer composer(skill, manner, seed);
  composer.Compose();
  return Together(composer.Cast());
}

Stereo HitSound(const skills::Skill& skill, const Manner& manner, int beat,
                uint32_t seed) {
  Composer composer(skill, manner, seed);
  composer.Compose();
  return Together(composer.Hit(static_cast<std::size_t>(beat)));
}

float FirstCut(const skills::Skill& skill) {
  return Composer(skill, {}, 0).FirstCut();
}

Samples Struck(monsters::Material material, uint32_t seed) {
  Noise noise(seed);
  Samples struck;
  switch (material) {
    default:
      Mix(struck, Hiss(noise, 0.12f, 420.0f, 0.8f, Pass::kBand, 0.002f, 0.025f),
          0.0f, 1.0f);
      Mix(struck, Crackle(noise, 0.12f, 500.0f, 1100.0f, 1.5f, 0.01f, 0.03f),
          0.01f, 0.5f);
      break;
    case monsters::BONE:
    case monsters::PLATE:
      // Hollow bones, knocking against each other after the first.
      for (int i = 0; i < 6; ++i) {
        const float at = i == 0 ? 0.0f
                                : 0.02f * static_cast<float>(i) +
                                      noise.Between(0.0f, 0.025f);
        const float hertz = noise.Between(520.0f, 1250.0f);
        const float gain = i == 0 ? 1.0f : noise.Between(0.2f, 0.55f);
        AddNote(struck, at, {.hertz = hertz, .decay = 0.012f, .gain = gain});
        AddNote(struck, at,
                {.hertz = 2.4f * hertz, .decay = 0.006f, .gain = 0.7f * gain});
      }
      Mix(struck, Click(noise, 1800.0f), 0.0f, 0.8f);
      break;
    case monsters::SHELL:
      AddNote(struck, 0.0f,
              {.hertz = noise.Between(620.0f, 760.0f),
               .decay = 0.018f,
               .gain = 1.0f});
      Mix(struck, Crackle(noise, 0.14f, 900.0f, 2300.0f, 2.5f, 0.001f, 0.03f),
          0.0f, 0.8f);
      break;
    case monsters::STONE:
      AddNote(struck, 0.0f,
              {.hertz = noise.Between(280.0f, 360.0f),
               .decay = 0.02f,
               .gain = 1.0f});
      Mix(struck, Click(noise, 2400.0f), 0.0f, 1.0f);
      Mix(struck, Crackle(noise, 0.35f, 350.0f, 1500.0f, 2.0f, 0.02f, 0.09f),
          0.01f, 0.8f);
      break;
  }
  FadeOut(struck);
  Normalize(struck, 0.4f);
  return struck;
}

Stereo Muffled(const Stereo& sound) {
  // In hertz, over which walls of people soak it up.
  constexpr float kOver = 2400.0f;
  Stereo muffled = sound;
  for (Samples* side : {&muffled.left, &muffled.right}) {
    Filter filter;
    for (float& sample : *side) {
      sample = filter.Run(sample, kOver).low;
    }
    FadeOut(*side);
  }
  return muffled;
}

}  // namespace nanommo
