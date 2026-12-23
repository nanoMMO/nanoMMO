#include "client/sound/mixer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <mutex>  // NOLINT(build/c++11)
#include <numbers>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "client/sound/synth.h"

namespace nanommo {

namespace {

// Indexed by Role.
constexpr std::array<std::size_t, kRoles> kMost = {10, 3, 6, 5, 4, 4, 8};

// Fade-out of a stolen voice, in samples.
constexpr int kFade = kRate / 200;

// Ducking envelope: hold, attack and release, in seconds.
constexpr float kDipHold = 0.07f;
constexpr float kDipDown = 0.002f;
constexpr float kDipUp = 0.09f;

// Limiter look-ahead in samples and release in seconds.
constexpr int kAhead = 88;
constexpr float kRecover = 0.12f;

constexpr std::size_t kLongestEcho = 8192;

struct Tap {
  /// Samples.
  std::size_t after;
  float gain;
};

// Round trips to reflectors at 3 to 17 m.
constexpr std::array<Tap, 5> kLeftTaps = {{{.after = 839, .gain = 0.30f},
                                           {.after = 1531, .gain = 0.22f},
                                           {.after = 2347, .gain = 0.17f},
                                           {.after = 3361, .gain = 0.11f},
                                           {.after = 4483, .gain = 0.08f}}};
constexpr std::array<Tap, 5> kRightTaps = {{{.after = 997, .gain = 0.28f},
                                            {.after = 1361, .gain = 0.23f},
                                            {.after = 2659, .gain = 0.16f},
                                            {.after = 3067, .gain = 0.12f},
                                            {.after = 4297, .gain = 0.08f}}};

constexpr std::array<std::size_t, 4> kLines = {1433, 1601, 1867, 2053};

float Constant(float seconds) {
  return 1.0f - std::exp(-1.0f / (seconds * kRate));
}

bool Dips(Role role) {
  switch (role) {
    case Role::kYourHit:
    case Role::kCall:
    case Role::kYourSkill:
      return false;
    default:
      return true;
  }
}

}  // namespace

Echoes::Echoes() : past_(kLongestEcho) {
  for (std::size_t i = 0; i < lines_.size(); ++i) {
    lines_[i].resize(kLines[i]);
  }
}

void Echoes::Add(std::span<const float> sent, std::span<float> left,
                 std::span<float> right) {
  constexpr std::size_t kWrap = kLongestEcho - 1;
  // Vegetation reflects little above 2.5 kHz.
  const float dull =
      Constant(1.0f / (2.0f * std::numbers::pi_v<float> *
                       (space_ == Space::kOpen ? 2500.0f : 5000.0f)));
  const float damp =
      Constant(1.0f / (2.0f * std::numbers::pi_v<float> * 3200.0f));
  // RT60 of 0.8 s.
  std::array<float, 4> feedback{};
  for (std::size_t i = 0; i < feedback.size(); ++i) {
    feedback[i] =
        std::pow(0.001f, static_cast<float>(kLines[i]) / (0.8f * kRate));
  }
  for (std::size_t i = 0; i < sent.size(); ++i) {
    past_[at_] = sent[i];
    float to_left = 0.0f;
    float to_right = 0.0f;
    for (std::size_t tap = 0; tap < kLeftTaps.size(); ++tap) {
      to_left +=
          kLeftTaps[tap].gain * past_[(at_ - kLeftTaps[tap].after) & kWrap];
      to_right +=
          kRightTaps[tap].gain * past_[(at_ - kRightTaps[tap].after) & kWrap];
    }
    at_ = (at_ + 1) & kWrap;
    dull_left_ += dull * (to_left - dull_left_);
    dull_right_ += dull * (to_right - dull_right_);
    float out_left = dull_left_;
    float out_right = dull_right_;
    // Feedback delay network. Gets no input for kOpen.
    std::array<float, 4> back{};
    float sum = 0.0f;
    for (std::size_t line = 0; line < lines_.size(); ++line) {
      const float heard = lines_[line][line_at_[line]];
      damped_[line] += damp * (heard - damped_[line]);
      back[line] = damped_[line] * feedback[line];
      sum += back[line];
    }
    const float in = space_ == Space::kHall ? 0.35f * sent[i] : 0.0f;
    for (std::size_t line = 0; line < lines_.size(); ++line) {
      // Householder matrix I - 2/n, which is lossless.
      lines_[line][line_at_[line]] = in + back[line] - 0.5f * sum;
      line_at_[line] = (line_at_[line] + 1) % lines_[line].size();
    }
    out_left += back[0] - back[2];
    out_right += back[1] - back[3];
    left[i] += out_left;
    right[i] += out_right;
  }
}

Mixer::Mixer() : ahead_(2 * kAhead) { voices_.reserve(2 * kVoices); }

std::size_t Mixer::MostOf(Role role) {
  return kMost[static_cast<std::size_t>(role)];
}

void Mixer::Play(const Shot& shot) {
  if (shot.take == nullptr || shot.take->frames() < 2 || shot.volume <= 0.0f) {
    return;
  }
  std::vector<Take> spent;
  {
    const std::scoped_lock lock(mutex_);
    asked_.push_back(shot);
    // Takes are released on the calling thread, since free() may block the
    // audio thread.
    spent.swap(spent_);
  }
}

void Mixer::set_space(Space space) {
  const std::scoped_lock lock(mutex_);
  space_ = space;
}

std::size_t Mixer::CountOf(std::optional<Role> role) const {
  return static_cast<std::size_t>(
      std::ranges::count_if(voices_, [role](const Voice& voice) {
        return voice.fading < 0 && (!role || voice.shot.role == *role);
      }));
}

std::size_t Mixer::Count() const {
  const std::scoped_lock lock(filling_);
  return CountOf(std::nullopt);
}

std::size_t Mixer::Count(Role role) const {
  const std::scoped_lock lock(filling_);
  return CountOf(role);
}

Mixer::Voice* Mixer::Weakest(std::optional<Role> role) {
  const auto loudness = [](const Voice& voice) {
    const float left =
        1.0f - static_cast<float>(
                   voice.at / static_cast<double>(voice.shot.take->frames()));
    return voice.shot.volume * left;
  };
  Voice* weakest = nullptr;
  for (Voice& voice : voices_) {
    if (voice.fading >= 0 || (role && voice.shot.role != *role)) {
      continue;
    }
    if (weakest == nullptr || voice.shot.role > weakest->shot.role ||
        (voice.shot.role == weakest->shot.role &&
         loudness(voice) < loudness(*weakest))) {
      weakest = &voice;
    }
  }
  return weakest;
}

void Mixer::Stop(Voice& voice) { voice.fading = voice.heard ? kFade : 0; }

void Mixer::Start(const Shot& shot) {
  constexpr int kSame = static_cast<int>(kTogether * kRate);
  const int wait = std::max(SamplesIn(shot.in), 0);
  if (shot.group != 0) {
    for (Voice& voice : voices_) {
      if (voice.fading < 0 && voice.shot.role == shot.role &&
          voice.shot.group == shot.group &&
          std::abs(voice.starts - wait) < kSame) {
        return;
      }
    }
  }
  const auto give_way = [&](Voice* weakest) {
    if (weakest == nullptr || weakest->shot.role < shot.role) {
      return false;
    }
    const double heard =
        weakest->shot.volume *
        (1.0 - weakest->at / static_cast<double>(weakest->shot.take->frames()));
    if (weakest->shot.role == shot.role && heard > shot.volume) {
      return false;
    }
    Stop(*weakest);
    return true;
  };
  if (CountOf(shot.role) >= MostOf(shot.role) &&
      !give_way(Weakest(shot.role))) {
    return;
  }
  if (CountOf(std::nullopt) >= kVoices && !give_way(Weakest(std::nullopt))) {
    return;
  }
  // The pool never reallocates on the audio thread.
  if (voices_.size() >= voices_.capacity()) {
    const auto over = std::ranges::find_if(
        voices_, [](const Voice& other) { return other.fading >= 0; });
    if (over == voices_.end()) {
      return;
    }
    spent_.push_back(std::move(over->shot.take));
    voices_.erase(over);
  }
  Voice voice = {.shot = shot, .starts = wait};
  voice.at = std::max(-shot.in, 0.0f) * kRate * shot.pitch;
  if (voice.at >= static_cast<double>(shot.take->frames() - 1)) {
    return;
  }
  // Equal-power pan with unit gain at the center.
  const float turn = 0.25f * std::numbers::pi_v<float> * (shot.pan + 1.0f);
  voice.left = std::numbers::sqrt2_v<float> * std::cos(turn) * shot.volume;
  voice.right = std::numbers::sqrt2_v<float> * std::sin(turn) * shot.volume;
  if (shot.dry) {
    voice.dull = 1.0f;
    voices_.push_back(std::move(voice));
    return;
  }
  voice.send = shot.volume * std::min(0.35f + 0.03f * shot.away, 1.0f);
  // Air absorption, a cutoff of 18 kHz near and 3.3 kHz at 40 m.
  const float hertz =
      18000.0f / (1.0f + std::max(shot.away - 4.0f, 0.0f) / 8.0f);
  voice.dull =
      1.0f - std::exp(-2.0f * std::numbers::pi_v<float> * hertz / kRate);
  voices_.push_back(std::move(voice));
}

void Mixer::Run(Voice& voice, std::span<float> left, std::span<float> right) {
  const Pcm& take = *voice.shot.take;
  const auto end = static_cast<double>(take.frames() - 1);
  const bool dips = Dips(voice.shot.role);
  const std::size_t from = std::min(
      static_cast<std::size_t>(std::max(voice.starts, 0)), left.size());
  voice.starts -= static_cast<int>(left.size());
  constexpr float kScale = 1.0f / 32768.0f;
  voice.heard = voice.heard || from < left.size();
  for (std::size_t i = from; i < left.size(); ++i) {
    if (voice.at >= end || voice.fading == 0) {
      voice.fading = 0;
      return;
    }
    const auto whole = static_cast<std::size_t>(voice.at);
    const auto part = static_cast<float>(voice.at - static_cast<double>(whole));
    float gain = dips ? dip_[i] : 1.0f;
    if (voice.fading > 0) {
      gain *= static_cast<float>(voice.fading) / kFade;
      --voice.fading;
    }
    for (std::size_t channel = 0; channel < take.channels; ++channel) {
      const std::size_t from_here = whole * take.channels + channel;
      const float sample =
          kScale *
          std::lerp(static_cast<float>(take.samples[from_here]),
                    static_cast<float>(take.samples[from_here + take.channels]),
                    part);
      float& past = voice.past[channel];
      past += voice.dull * (sample - past);
    }
    voice.at += voice.shot.pitch;
    const float to_left = gain * voice.past.front();
    const float to_right = gain * voice.past[take.channels - 1];
    left[i] += voice.left * to_left;
    right[i] += voice.right * to_right;
    sent_[i] += 0.5f * voice.send * (to_left + to_right);
  }
}

void Mixer::Limit(std::span<float> left, std::span<float> right) {
  const float recover = Constant(kRecover);
  // Attack within the look-ahead.
  const float attack = Constant(0.25f * kAhead / kRate);
  for (std::size_t i = 0; i < left.size(); ++i) {
    const float peak = std::max(std::abs(left[i]), std::abs(right[i]));
    const float need = peak > kCeiling ? kCeiling / peak : 1.0f;
    if (need <= held_ || hold_ <= 0) {
      held_ = need;
      hold_ = kAhead;
    } else {
      --hold_;
    }
    gain_ += (held_ < gain_ ? attack : recover) * (held_ - gain_);
    std::swap(left[i], ahead_[2 * ahead_at_]);
    std::swap(right[i], ahead_[2 * ahead_at_ + 1]);
    ahead_at_ = (ahead_at_ + 1) % kAhead;
    left[i] = std::clamp(left[i] * gain_, -kCeiling, kCeiling);
    right[i] = std::clamp(right[i] * gain_, -kCeiling, kCeiling);
  }
}

void Mixer::Dip() {
  const float down = Constant(kDipDown);
  const float up = Constant(kDipUp);
  const auto length = static_cast<int>(dip_.size());
  // First hit of the local player to start in this block.
  int next = length;
  for (const Voice& voice : voices_) {
    if (voice.shot.role == Role::kYourHit && voice.fading < 0 &&
        voice.starts >= 0) {
      next = std::min(next, voice.starts);
    }
  }
  for (int i = 0; i < length; ++i) {
    if (i == next) {
      ducking_ = static_cast<int>(kDipHold * kRate);
    }
    const bool low = ducking_ > 0;
    ducking_ -= low ? 1 : 0;
    duck_ += (low ? down : up) * ((low ? kDucked : 1.0f) - duck_);
    dip_[static_cast<std::size_t>(i)] = duck_;
  }
}

void Mixer::Fill(std::span<float> left, std::span<float> right) {
  const std::scoped_lock filling(filling_);
  std::ranges::fill(left, 0.0f);
  std::ranges::fill(right, 0.0f);
  sent_.assign(left.size(), 0.0f);
  dip_.assign(left.size(), 1.0f);
  // try_lock keeps the audio thread from blocking. Missed shots start in the
  // next block.
  if (const std::unique_lock lock(mutex_, std::try_to_lock); lock.owns_lock()) {
    for (const Shot& shot : asked_) {
      Start(shot);
    }
    asked_.clear();
    echoes_.set_space(space_);
    for (Voice& voice : voices_) {
      if (voice.fading == 0) {
        spent_.push_back(std::move(voice.shot.take));
      }
    }
    std::erase_if(voices_, [](const Voice& v) { return v.fading == 0; });
  }
  Dip();
  for (Voice& voice : voices_) {
    if (voice.fading != 0) {
      Run(voice, left, right);
    }
  }
  echoes_.Add(sent_, left, right);
  Limit(left, right);
}

}  // namespace nanommo
