#include "client/figures/idles.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

#include "common/content/rig.h"

namespace nanommo {

namespace {

// Dice of Chance().
enum Die : uint32_t {
  kFirstStance,
  kStanceLength,
  kStanceStart,
  kStance,
  kStanceSide,
  kFidgetLength,
  kFidgetStart,
  kFidget,
  kFidgetSide,
  kReady,
};

// Seconds.
constexpr float kSettles = 1.0f;
constexpr float kSettlesWithin = 2.0f;
constexpr float kHolds = 18.0f;
constexpr float kHoldsWithin = 9.0f;
constexpr float kFidgets = 6.0f;
constexpr float kFidgetsWithin = 4.0f;
// Seconds between the end of a fidget and the next slot at the least.
constexpr float kPause = 1.0f;

// Share of a slot of a stance by which it starts earlier or later.
constexpr float kUneven = 0.2f;

// Seconds in which a stance is left while the next one is taken.
constexpr float kOverlap = 0.35f;

// Milliseconds in which the sway gives way to a fidget, and how far.
constexpr float kStills = 400.0f;
constexpr float kStilled = 0.75f;

float StanceStart(uint32_t id, int slot) {
  const float first = kSettles + kSettlesWithin * Chance(id, 0, kFirstStance);
  if (slot <= 0) {
    return first;
  }
  const float length = kHolds + kHoldsWithin * Chance(id, 0, kStanceLength);
  const float off =
      kUneven *
      (2.0f * Chance(id, static_cast<uint32_t>(slot), kStanceStart) - 1.0f);
  return first + length * (static_cast<float>(slot) + off);
}

float FidgetLength(uint32_t id, float longest) {
  return std::max(kFidgets, longest + kPause) +
         kFidgetsWithin * Chance(id, 0, kFidgetLength);
}

bool TurnsTheHand(const skills::Move& move) {
  return std::ranges::any_of(move.keys(), [](const skills::Key& key) {
    return std::ranges::contains(key.turns(), skills::RIGHT_HAND,
                                 &skills::Turn::joint);
  });
}

}  // namespace

float Chance(uint32_t id, uint32_t slot, uint32_t die) {
  uint32_t x = id * 0x9E3779B1u ^ (slot + 1) * 0x85EBCA77u ^ die * 0xC2B2AE3Du;
  // Finalizer of MurmurHash3.
  x ^= x >> 16;
  x *= 0x85EBCA6Bu;
  x ^= x >> 13;
  x *= 0xC2B2AE35u;
  x ^= x >> 16;
  return static_cast<float>(x >> 8) / 16777216.0f;
}

Slot StanceSlot(uint32_t id, float seconds) {
  const float first = StanceStart(id, 0);
  if (seconds < first) {
    return {.left = first - seconds};
  }
  const float length = kHolds + kHoldsWithin * Chance(id, 0, kStanceLength);
  int slot = static_cast<int>((seconds - first) / length);
  if (seconds < StanceStart(id, slot)) {
    --slot;
  } else if (seconds >= StanceStart(id, slot + 1)) {
    ++slot;
  }
  return {.index = slot,
          .into = seconds - StanceStart(id, slot),
          .left = StanceStart(id, slot + 1) - seconds};
}

int FidgetSlot(uint32_t id, float seconds, float longest) {
  return static_cast<int>(std::max(seconds, 0.0f) / FidgetLength(id, longest));
}

float FidgetStart(uint32_t id, int slot, float length, float longest) {
  const float whole = FidgetLength(id, longest);
  return whole * static_cast<float>(slot) +
         (whole - length) *
             Chance(id, static_cast<uint32_t>(slot), kFidgetStart);
}

float LetsGo(const Stow& stow) {
  return std::clamp((stow.share - Stow::kHung) / (1.0f - Stow::kHung), 0.0f,
                    1.0f);
}

Hands HandsOf(const Figure& figure, bool weapon, bool off_hand, bool leaving) {
  const bool holds = weapon || off_hand;
  if (figure.npc || figure.monster || figure.stows[0].rest < 0.0f) {
    return {.full = holds,
            .free = holds ? 0.0f : 1.0f,
            .npc = figure.npc ? figure.kind : 0,
            .stopped = figure.stopped,
            .heed = figure.heed};
  }
  std::array<Stow, 2> stows = figure.stows;
  if (leaving && !Going(figure.to)) {
    // An attack draws the weapons while the idle blends out.
    for (Stow& stow : stows) {
      stow.share =
          stow.share > 0.0f
              ? std::min(stow.share + figure.to_time / Stow::kDraw, 1.0f)
              : 0.0f;
    }
  }
  const Stow& stow = stows[0];
  Hands hands{.calm = stow.share, .free = stow.share};
  if (weapon) {
    hands.free = std::min(hands.free, LetsGo(stow));
  }
  if (off_hand) {
    hands.free = std::min(hands.free, LetsGo(stows[1]));
  }
  if (stow.share <= 0.0f) {
    // The next motion has reset the rest already.
    hands.ready = leaving ? figure.from_time
                          : std::min(figure.to_time, Stow::kRest - stow.rest);
  }
  return hands;
}

Idles::Idles(const google::protobuf::RepeatedPtrField<rig::Idle>& idles,
             const Rigging& rigging) {
  for (int i = 0; i < idles.size(); ++i) {
    places_[idles[i].name()] = i;
  }
  for (const rig::Idle& from : idles) {
    Idle& idle = idles_.emplace_back(
        Idle{.moves = {rigging.Of(from.move()), rigging.Of(from.move(), true)},
             .weight = from.weight(),
             .free_hands = from.free_hands(),
             .either_side = from.either_side(),
             .over = from.over().empty() ? -1 : places_[from.over()],
             .npcs = {from.npcs().begin(), from.npcs().end()},
             .wields = TurnsTheHand(from.move())});
    for (RiggedMove& move : idle.moves) {
      move.plants = true;
    }
    const int index = static_cast<int>(idles_.size()) - 1;
    switch (from.kind()) {
      case rig::Idle::STANCE:
        stances_.push_back(index);
        break;
      case rig::Idle::READY:
        ready_.push_back(index);
        break;
      case rig::Idle::PETTED:
        petted_ = index;
        break;
      default:
        if (from.first()) {
          firsts_.push_back(index);
          break;
        }
        fidgets_.push_back(index);
        if (idle.npcs.empty()) {
          longest_ = std::max(longest_, idle.moves[0].ms / 1000.0f);
        }
        for (const uint32_t npc : idle.npcs) {
          longest_of_[npc] =
              std::max(longest_of_[npc], idle.moves[0].ms / 1000.0f);
        }
    }
  }
}

bool Idles::Idle::For(uint32_t npc) const {
  return npcs.empty() || std::ranges::contains(npcs, npc);
}

int Idles::Pick(const std::vector<int>& those, uint32_t id, int slot,
                uint32_t die, const Hands& hands, int over) const {
  // A pick that isn't allowed is replaced, which keeps the others as they are
  // when the hands fill or empty.
  const auto pick = [&](uint32_t roll, bool all) {
    const auto open = [&](const Idle& idle) {
      return idle.For(hands.npc) &&
             (all || !((idle.free_hands && hands.full) ||
                       (idle.over >= 0 && idle.over != over)));
    };
    uint32_t total = 0;
    for (const int index : those) {
      total += open(idles_[index]) ? idles_[index].weight : 0;
    }
    float left = Chance(id, static_cast<uint32_t>(slot), roll) *
                 static_cast<float>(total);
    for (const int index : those) {
      const Idle& idle = idles_[index];
      if (!open(idle)) {
        continue;
      }
      left -= static_cast<float>(idle.weight);
      if (left < 0.0f) {
        return index;
      }
    }
    return -1;
  };
  const int first = pick(die, true);
  if (first < 0) {
    return -1;
  }
  const Idle& idle = idles_[first];
  const bool allowed = !((idle.free_hands && hands.full) ||
                         (idle.over >= 0 && idle.over != over));
  return allowed ? first : pick(die + 100, false);
}

int Idles::StanceOf(uint32_t id, int slot, const Hands& hands) const {
  return slot < 0 ? -1 : Pick(stances_, id, slot, kStance, hands, -1);
}

bool Idles::Mirrored(int idle, uint32_t id, int slot, uint32_t die) const {
  return idles_[idle].either_side &&
         Chance(id, static_cast<uint32_t>(slot), die) < 0.5f;
}

std::vector<Idles::Playing> Idles::Held(std::string_view name) const {
  const auto found = places_.find(name);
  if (found == places_.end()) {
    return {};
  }
  return {{.idle = found->second, .ms = idles_[found->second].moves[0].ms}};
}

std::vector<Idles::Playing> Idles::Petted(float seconds) const {
  const float ms = 1000.0f * seconds;
  if (petted_ < 0 || ms > idles_[petted_].moves[0].ms) {
    return {};
  }
  return {{.idle = petted_, .ms = ms}};
}

std::vector<Idles::Playing> Idles::At(uint32_t id, float seconds,
                                      const Hands& hands) const {
  std::vector<Playing> playing;
  if (const auto first = std::ranges::find_if(
          firsts_, [&](int idle) { return idles_[idle].For(hands.npc); });
      hands.stopped && first != firsts_.end()) {
    const float length = idles_[*first].moves[0].ms / 1000.0f;
    if (seconds < length) {
      return {{.idle = *first,
               .ms = 1000.0f * seconds,
               .share = 1.0f - hands.heed}};
    }
    seconds -= length;
  }
  const auto longest_of = longest_of_.find(hands.npc);
  const float longest = longest_of != longest_of_.end()
                            ? std::max(longest_, longest_of->second)
                            : longest_;
  if (hands.ready > 0.0f && !ready_.empty()) {
    const int idle = Pick(ready_, id, 0, kReady, hands, -1);
    if (idle >= 0) {
      const float ms = idles_[idle].moves[0].ms;
      playing.push_back(
          {.idle = idle, .ms = std::min(1000.0f * hands.ready, ms)});
    }
  }
  const auto stance = [&](int slot, float in, float out) {
    const int idle = StanceOf(id, slot, hands);
    if (idle < 0) {
      return;
    }
    const float ms = idles_[idle].moves[0].ms;
    const float gate = (idles_[idle].free_hands ? hands.free : hands.calm) *
                       (1.0f - hands.heed);
    const float at = std::min({1000.0f * in, 1000.0f * out, ms, gate * ms});
    if (at > 0.0f) {
      playing.push_back({.idle = idle,
                         .mirrored = Mirrored(idle, id, slot, kStanceSide),
                         .ms = at});
    }
  };
  const Slot now = StanceSlot(id, seconds);
  if (!stances_.empty() && now.index >= 0) {
    if (now.index > 0 && now.into < kOverlap) {
      stance(now.index - 1, kHolds, kOverlap - now.into);
    }
    stance(now.index, now.into, now.left + kOverlap);
  }
  if (fidgets_.empty()) {
    return playing;
  }
  const int slot = FidgetSlot(id, seconds, longest);
  // The stance decides which fidgets there are, and a fidget whether it fits
  // into the time of the stance.
  const auto fits = [&](int index) {
    const float length = idles_[index].moves[0].ms / 1000.0f;
    const float start = FidgetStart(id, slot, length, longest);
    return std::pair{start, start + length};
  };
  const Slot whole =
      StanceSlot(id, FidgetStart(id, slot, longest, longest) + longest / 2.0f);
  const int over = stances_.empty() ? -1 : StanceOf(id, whole.index, hands);
  const int idle = Pick(fidgets_, id, slot, kFidget, hands, over);
  if (idle < 0) {
    return playing;
  }
  const auto [start, end] = fits(idle);
  if (seconds < start || seconds >= end) {
    return playing;
  }
  if (!stances_.empty()) {
    const float takes = over >= 0 ? idles_[over].moves[0].ms / 1000.0f : 0.0f;
    const Slot first = StanceSlot(id, start - takes);
    const Slot last = StanceSlot(id, end + takes);
    if (first.index != whole.index || last.index != whole.index ||
        whole.index < 0) {
      return playing;
    }
  }
  const float share =
      (idles_[idle].free_hands ? hands.free : hands.calm) * (1.0f - hands.heed);
  if (share > 0.0f) {
    playing.push_back({.idle = idle,
                       .mirrored = Mirrored(idle, id, slot, kFidgetSide),
                       .ms = 1000.0f * (seconds - start),
                       .share = share});
  }
  return playing;
}

PlayedMove Idles::MoveOf(const Playing& playing) const {
  return {.move = &idles_[playing.idle].moves[playing.mirrored ? 1 : 0],
          .ms = playing.ms,
          .share = playing.share};
}

float Idles::Calm(const std::vector<Playing>& playing) const {
  float calm = 1.0f;
  for (const Playing& one : playing) {
    if (std::ranges::contains(fidgets_, one.idle) ||
        std::ranges::contains(firsts_, one.idle)) {
      const float ends = idles_[one.idle].moves[0].ms - one.ms;
      const float in = std::clamp(std::min(one.ms, ends) / kStills, 0.0f, 1.0f);
      calm = std::min(calm, 1.0f - kStilled * one.share * in);
    }
  }
  return calm;
}

float Idles::Wielding(const std::vector<Playing>& playing) const {
  float wielding = 0.0f;
  for (const Playing& one : playing) {
    if (idles_[one.idle].wields) {
      const float ends = idles_[one.idle].moves[0].ms - one.ms;
      const float in = std::clamp(std::min(one.ms, ends) / kStills, 0.0f, 1.0f);
      wielding = std::max(wielding, one.share * in);
    }
  }
  return wielding;
}

}  // namespace nanommo
