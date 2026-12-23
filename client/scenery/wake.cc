#include "client/scenery/wake.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace nanommo {

namespace {

// In meters between rings, about a third of a second of walking.
constexpr float kStep = 0.6f;
// In seconds between the rings of one who stands.
constexpr float kStill = 1.5f;
// In meters of water, for a ring at its strongest and for none.
constexpr float kDeep = 0.25f;
constexpr float kDamp = 0.02f;
// Strength of a swimmer's arcs, which also sets how long they last.
constexpr float kSwimmer = 0.5f;
// In seconds.
constexpr float kForget = 5.0f;
// In meters from the eye.
constexpr float kSeen = 60.0f;

int CourseOf(float dx, float dz) {
  const float turns = std::atan2(dx, dz) / (2.0f * std::numbers::pi_v<float>);
  const int nearest = static_cast<int>(
      std::lround((turns + 1.0f) * static_cast<float>(Wake::kCourses)));
  return 1 + nearest % Wake::kCourses;
}

}  // namespace

void Wake::Stir(uint64_t who, float x, float z, float deep, float now,
                bool swims) {
  if (deep <= kDamp) {
    waders_.erase(who);
    return;
  }
  const float strength = std::clamp(deep / kDeep, 0.35f, 1.0f);
  const auto [it, stepped_in] = waders_.try_emplace(who);
  Wader& wader = it->second;
  wader.seen = now;
  const float moved = std::hypot(x - wader.x, z - wader.z);
  if (swims && !stepped_in && moved >= kStep) {
    ripples_.push_back({.x = x,
                        .z = z,
                        .born = now,
                        .strength = kSwimmer,
                        .course = CourseOf(x - wader.x, z - wader.z)});
  } else if (stepped_in || moved >= kStep) {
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
    return now - ripple.born > kLife * ripple.strength || now < ripple.born ||
           std::hypot(ripple.x - eye_x, ripple.z - eye_z) > kSeen;
  });
  if (std::ssize(ripples_) > kMost) {
    std::ranges::stable_sort(ripples_, {}, &Ripple::born);
    ripples_.erase(ripples_.begin(), ripples_.end() - kMost);
  }
}

}  // namespace nanommo
