#include "client/scenery/wake.h"

#include <algorithm>
#include <cmath>

namespace nanommo {

namespace {

// In metres, how far a figure goes between one ring and the next, which a
// walk covers in about a third of a second.
constexpr float kStep = 0.45f;
// In seconds, how often one standing in the water stirs it.
constexpr float kStill = 1.5f;
// In metres of water, how deep it is where a ring is at its strongest, and how
// shallow it can be before there's none.
constexpr float kDeep = 0.25f;
constexpr float kDamp = 0.02f;
// In seconds, how long a figure out of sight is remembered for.
constexpr float kForget = 5.0f;
// In metres from where we look from, how far off a ring can still be seen.
constexpr float kSeen = 60.0f;

}  // namespace

void Wake::Stir(uint64_t who, float x, float z, float deep, float now) {
  if (deep <= kDamp) {
    waders_.erase(who);
    return;
  }
  const float strength = std::clamp(deep / kDeep, 0.35f, 1.0f);
  const auto [it, stepped_in] = waders_.try_emplace(who);
  Wader& wader = it->second;
  wader.seen = now;
  const float moved = std::hypot(x - wader.x, z - wader.z);
  if (stepped_in || moved >= kStep) {
    ripples_.push_back({.x = x,
                        .z = z,
                        .born = now,
                        .strength = stepped_in ? 1.0f : strength});
  } else if (now - wader.last >= kStill) {
    ripples_.push_back(
        {.x = x, .z = z, .born = now, .strength = 0.4f * strength});
  } else {
    return;
  }
  wader.x = x;
  wader.z = z;
  wader.last = now;
}

void Wake::Splash(float x, float z, float strength, float now) {
  ripples_.push_back({.x = x, .z = z, .born = now, .strength = strength});
}

void Wake::Settle(float now, float eye_x, float eye_z) {
  std::erase_if(waders_, [now](const auto& wader) {
    return now - wader.second.seen > kForget;
  });
  std::erase_if(ripples_, [&](const Ripple& ripple) {
    return now - ripple.born > kLife || now < ripple.born ||
           std::hypot(ripple.x - eye_x, ripple.z - eye_z) > kSeen;
  });
  if (std::ssize(ripples_) > kMost) {
    // The newest, which are the strongest, at the back.
    std::ranges::stable_sort(ripples_, {}, &Ripple::born);
    ripples_.erase(ripples_.begin(), ripples_.end() - kMost);
  }
}

}  // namespace nanommo
