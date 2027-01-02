#include "client/figures/transits.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <vector>

#include <raymath.h>

#include "client/figures/characters.h"
#include "client/figures/lazy_characters.h"
#include "client/figures/summons.h"
#include "client/scenery/knots.h"
#include "client/scenery/weather.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

// Seconds in which a body fades in, after kGathering.
constexpr float kForming = 1.1f;

// Frame::clear from which petals show.
constexpr float kSeen = 0.3f;

// Radius of the petals of a standing body, as a share of the height.
constexpr float kWide = 0.17f;

Color PetalsOf(const Figure& figure, const LazyCharacters& monsters) {
  const Characters* body =
      figure.monster ? monsters.Find(figure.kind) : nullptr;
  return body != nullptr ? ColorTint(body->coat(), figure.color) : figure.color;
}

void SendPetals(const Figure& figure, const Transits::Frame& frame) {
  const float height = HeightOf(figure);
  const Color color = PetalsOf(figure, frame.monsters);
  if (figure.to != protocol::MOTION_DEAD) {
    frame.weather.Scatter(figure.position, kWide * height, height, color);
    return;
  }
  // A dead body lies behind the feet.
  const Vector3 ahead = {std::sin(figure.yaw), 0.0f, std::cos(figure.yaw)};
  frame.weather.Scatter(
      Vector3Subtract(figure.position, Vector3Scale(ahead, 0.15f * height)),
      0.3f * height, 0.7f * height, color);
}

}  // namespace

void Transits::Clear() {
  leaving_.clear();
  arriving_.clear();
  swallowed_.clear();
  new_land_ = true;
}

void Transits::Follow(const std::vector<Figure>& before,
                      std::vector<Figure>& now, const Frame& frame) {
  std::map<uint64_t, const Figure*> here;
  for (const Figure& figure : now) {
    here[Who(figure)] = &figure;
  }
  for (const Figure& figure : before) {
    const auto found = here.find(Who(figure));
    if (found == here.end() && !figure.monster && !figure.npc &&
        figure.dissolve < 1.0f) {
      leaving_.push_back(figure);
      if (figure.dissolve <= 0.0f && !Swallow(figure, frame)) {
        SendPetals(figure, frame);
      }
    } else if (found != here.end() && figure.dissolve <= 0.0f &&
               found->second->dissolve > 0.0f) {
      SendPetals(*found->second, frame);
    }
  }
  for (Figure& figure : now) {
    Pull(figure);
  }
  Arrive(before, now, frame);
}

void Transits::Arrive(const std::vector<Figure>& before,
                      std::vector<Figure>& now, const Frame& frame) {
  if (!arrivals_ || now.empty()) {
    return;
  }
  std::map<uint64_t, float> dissolved;
  for (const Figure& figure : before) {
    dissolved[Who(figure)] = figure.dissolve;
  }
  for (Figure& figure : now) {
    const uint64_t who = Who(figure);
    const auto was = dissolved.find(who);
    const bool alive = figure.dissolve <= 0.0f && !figure.npc;
    // Beyond kPetalsShow the figure walked into view.
    const bool came =
        was == dissolved.end()
            ? !figure.monster &&
                  (figure.you ||
                   (!new_land_ && Vector3Distance(figure.position,
                                                  frame.target) < kPetalsShow))
            : was->second >= 1.0f && !arriving_.contains(who);
    if (alive && came) {
      arriving_[who] = 0.0f;
    }
    const auto forming = arriving_.find(who);
    if (forming == arriving_.end()) {
      continue;
    }
    // Wait until the loading screen has faded.
    if (forming->second == 0.0f && frame.clear > kSeen) {
      const float height = HeightOf(figure);
      frame.weather.Gather(figure.position, kWide * height, height,
                           PetalsOf(figure, frame.monsters));
      forming->second = 1e-3f;
    }
    figure.dissolve = std::max(
        figure.dissolve,
        1.0f - Clamp((forming->second - kGathering) / kForming, 0.0f, 1.0f));
    if (forming->second >= kGathering + kForming) {
      arriving_.erase(forming);
    }
  }
  new_land_ = false;
}

void Transits::set_swallowed(const Figure& you, bool swallowed,
                             const Frame& frame) {
  if (swallowed_.contains(Who(you)) == swallowed) {
    return;
  }
  if (swallowed) {
    Swallow(you, frame);
  } else {
    swallowed_.erase(Who(you));
  }
}

bool Transits::Swallow(const Figure& figure, const Frame& frame) {
  const Knot* knot =
      frame.knots.Swallow(figure.position, kPassageReach + kPassageLead);
  if (knot == nullptr) {
    return false;
  }
  swallowed_[Who(figure)] = {.knot = knot->at, .from = figure.position};
  const float height = HeightOf(figure);
  frame.weather.Gather(Vector3Subtract(knot->at, {0.0f, 0.5f * height, 0.0f}),
                       kWide * height, height, figure.color);
  return true;
}

void Transits::Pull(Figure& figure) const {
  const auto into = swallowed_.find(Who(figure));
  if (into == swallowed_.end()) {
    return;
  }
  const auto& [knot, from, seconds] = into->second;
  const float drawn = Knots::Drawn(seconds);
  figure.position = Knots::Path(knot, from, drawn);
  figure.dissolve = std::max(figure.dissolve, drawn * drawn);
}

void Transits::Update(float seconds) {
  for (auto& [who, swallowed] : swallowed_) {
    swallowed.seconds += seconds;
  }
  std::erase_if(swallowed_, [](const auto& entry) {
    return entry.second.seconds > 10.0f * Knots::kSwallow;
  });
  for (Figure& figure : leaving_) {
    if (swallowed_.contains(Who(figure))) {
      Pull(figure);
    } else {
      figure.dissolve += seconds / Animator::kCrumble;
    }
  }
  for (auto& [who, age] : arriving_) {
    age += age > 0.0f ? seconds : 0.0f;
  }
  std::erase_if(arriving_, [](const auto& entry) {
    return entry.second > 2.0f * (kGathering + kForming);
  });
  std::erase_if(leaving_,
                [](const Figure& figure) { return figure.dissolve >= 1.0f; });
}

}  // namespace nanommo
