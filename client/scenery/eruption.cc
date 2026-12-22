#include "client/scenery/eruption.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/scenery/shapes.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// In seconds, how long a surge holds before it dies down, and how slowly.
constexpr float kHold = 1.4f;
constexpr float kDies = 1.3f;

}  // namespace

Vector3 Eruption::Thrown::At(float t) const {
  return {from.x + speed.x * t, from.y + speed.y * t - 0.5f * kGravity * t * t,
          from.z + speed.z * t};
}

Eruption::Eruption(const Volcano& volcano, int sparks, uint32_t seed)
    : mouth_{volcano.x, volcano.Height(0.0f, 0.5f * volcano.crater), volcano.z},
      wide_(0.45f * volcano.crater),
      seed_(seed),
      sparks_(static_cast<std::size_t>(sparks)) {
  for (Thrown& spark : sparks_) {
    Throw(spark);
    // Already on its way, for a fountain from the first frame.
    spark.since = spark.flight * Next();
  }
}

float Eruption::Next() { return Roll(seed_, ++rolls_, 0); }

void Eruption::Surge(float strength) {
  strength_ = std::max(strength_, 0.25f * strength);
  held_ = std::max(held_, kHold * strength);
  next_bomb_ = std::min(next_bomb_, 0.2f);
  next_bolt_ = std::min(next_bolt_, 0.35f);
}

void Eruption::Throw(Thrown& spark) {
  // In pulses, which send a jet higher than the ones round it.
  const float jet = std::pow(Next(), 2.2f);
  const float up = 9.0f + (15.0f + 19.0f * strength_) * jet;
  const float out = (0.10f + 0.24f * Next()) * up;
  const float way = kTurn * Next();
  const float in = wide_ * std::sqrt(Next());
  const float at = kTurn * Next();
  spark.from = {mouth_.x + in * std::cos(at), mouth_.y,
                mouth_.z + in * std::sin(at)};
  spark.speed = {out * std::cos(way), up, out * std::sin(way)};
  spark.since = 0.0f;
  spark.flight = 2.0f * up / kGravity * Between(0.85f, 1.25f);
  spark.size = Between(0.22f, 0.5f) * (1.0f + 0.5f * strength_);
}

void Eruption::Launch(std::span<const Vector3> places) {
  const auto pick = std::min(
      static_cast<std::size_t>(Next() * static_cast<float>(places.size())),
      places.size() - 1);
  const Vector3 to = places[pick];
  const float far = std::hypot(to.x - mouth_.x, to.z - mouth_.z);
  Thrown bomb;
  bomb.from = mouth_;
  bomb.flight = 3.4f + 0.012f * far + 0.8f * Next();
  bomb.speed = Vector3Scale(Vector3Subtract(to, mouth_), 1.0f / bomb.flight);
  bomb.speed.y += 0.5f * kGravity * bomb.flight;
  bomb.size = Between(0.55f, 1.0f);
  bombs_.push_back(bomb);
}

void Eruption::Strike() {
  const Vector3 top{mouth_.x + Between(-22.0f, 30.0f),
                    mouth_.y + Between(48.0f, 74.0f), mouth_.z - 1.0f};
  const float side = Next() < 0.5f ? -1.0f : 1.0f;
  const float leans = side * Between(0.15f, 0.8f);
  const int steps = 14 + static_cast<int>(8.0f * Next());
  const auto path = [&](Vector3 from, float lean, int count, float length) {
    std::vector<Vector3> points = {from};
    for (int k = 0; k < count; ++k) {
      from = {from.x + length * (lean + Between(-1.0f, 1.0f)),
              from.y - length * Between(0.35f, 1.0f), from.z};
      points.push_back(from);
    }
    return points;
  };
  Bolt bolt;
  bolt.paths.push_back(path(top, leans, steps, 3.0f));
  bolt.middle = bolt.paths[0][static_cast<std::size_t>(steps / 2)];
  for (int fork = 0; fork < 3; ++fork) {
    const auto from = static_cast<std::size_t>(Between(0.1f, 0.8f) *
                                               static_cast<float>(steps));
    const Vector3 start = bolt.paths[0][from];
    bolt.paths.push_back(path(start, leans + Between(-1.4f, 1.4f), 6, 2.0f));
  }
  struck_.push_back(bolt.middle);
  bolts_.push_back(std::move(bolt));
}

void Eruption::Update(float seconds, std::span<const Vector3> places) {
  held_ = std::max(held_ - seconds, 0.0f);
  const float to = held_ > 0.0f ? 1.0f : 0.0f;
  const float rate = held_ > 0.0f ? 5.0f : 1.0f / kDies;
  strength_ += (to - strength_) * (1.0f - std::exp(-rate * seconds));

  for (Thrown& spark : sparks_) {
    spark.since += seconds;
    if (spark.since >= spark.flight) {
      Throw(spark);
    }
  }

  next_bomb_ -= seconds;
  if (next_bomb_ <= 0.0f && !places.empty()) {
    Launch(places);
    next_bomb_ = Between(2.2f, 5.0f) * (1.0f - 0.92f * strength_);
  }
  for (Thrown& bomb : bombs_) {
    bomb.since += seconds;
    if (bomb.since >= bomb.flight) {
      splashes_.push_back({.at = bomb.At(bomb.flight),
                           .size = bomb.size,
                           .seed = static_cast<uint32_t>(++rolls_)});
    }
  }
  std::erase_if(bombs_,
                [](const Thrown& bomb) { return bomb.since >= bomb.flight; });
  for (Splash& splash : splashes_) {
    splash.since += seconds;
  }
  std::erase_if(splashes_,
                [](const Splash& splash) { return splash.since >= kSplash; });

  next_bolt_ -= seconds;
  if (next_bolt_ <= 0.0f) {
    Strike();
    next_bolt_ = Between(4.5f, 10.0f) * (1.0f - 0.8f * strength_);
  }
  for (Bolt& bolt : bolts_) {
    bolt.since += seconds;
  }
  std::erase_if(bolts_, [](const Bolt& bolt) { return bolt.since >= kBolt; });
}

float Eruption::flash() const {
  float brightest = 0.0f;
  for (const Bolt& bolt : bolts_) {
    const float t = bolt.since / kBolt;
    // A strike and its weaker return, which fade.
    const float back = t < 0.4f ? 0.0f : 0.55f * std::exp(-9.0f * (t - 0.4f));
    brightest = std::max(brightest, std::max(std::exp(-7.0f * t), back));
  }
  return brightest;
}

std::vector<Vector3> Eruption::TakeStruck() {
  return std::exchange(struck_, {});
}

}  // namespace nanommo
