#include "client/figures/mounts.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include <raymath.h>

#include "client/scenery/weather.h"

namespace nanommo {

namespace {

// Seconds. A rider gets on once enough of the mount has formed.
constexpr float kGettingOnFrom = 0.3f;
constexpr float kGettingOn = 0.4f;
constexpr float kGettingOff = 0.35f;

// Meters. Radius and height of the petals.
constexpr float kWide = 0.6f;
constexpr float kTall = 1.5f;

// Meters that a rider rises on the way over the animal's back.
constexpr float kSwingOver = 0.25f;

// Meters from the middle of the back to a rider's hips, and from the hips of
// the animal to the neck as a share.
constexpr float kSaddle = 0.24f;
constexpr float kSaddleAlong = 0.45f;

// Depth in meters from which a mount swims, which keeps the head and the back
// out of the water, and the radians that it lifts the nose by.
constexpr float kSwims = 0.8f;
constexpr float kNoseUp = 0.2f;

// Meters. Radius of the back that a cloak rests on, and how far it lies under
// the cloth. With wings, the cloak lies on their feathers.
constexpr float kBarrel = 0.335f;
constexpr float kBarrelBelow = 0.07f;
constexpr float kWingedBarrel = 0.8f;
constexpr float kWingedBelow = 0.02f;

float Eased(float t) { return t * t * (3.0f - 2.0f * t); }

}  // namespace

monsters::Body Tacked(monsters::Body body, const items::Mount& mount) {
  body.mutable_parts()->MergeFrom(mount.tack());
  return body;
}

void Mounts::Forget() {
  looks_.clear();
  Clear();
}

uint32_t Mounts::WornBy(const Figure& rider) const {
  if (rider.to == protocol::MOTION_DEAD) {
    return 0;
  }
  const auto worn = std::ranges::find_if(
      rider.wearing, [this](uint32_t item) { return looks_.contains(item); });
  return worn == rider.wearing.end() ? 0 : *worn;
}

void Mounts::Seat(std::vector<Figure>& figures,
                  const std::vector<Figure>& before, const Frame& frame) {
  all_.clear();
  backs_.clear();
  for (Figure& figure : figures) {
    Ride(figure, before, frame);
  }
  Leave(frame);
}

void Mounts::Ride(Figure& rider, const std::vector<Figure>& before,
                  const Frame& frame) {
  const uint64_t who = Who(rider);
  const uint32_t item = WornBy(rider);
  auto ridden = ridden_.find(who);
  if (item == 0) {
    if (ridden != ridden_.end()) {
      GetOff(rider, ridden->second, frame);
    }
    return;
  }
  if (ridden == ridden_.end() || ridden->second.summons.item != item ||
      ridden->second.summons.left) {
    // Riders who come into view are in the saddle already.
    const bool known = std::ranges::contains(before, who, Who);
    ridden =
        ridden_
            .insert_or_assign(
                who, Ridden{.summons = Summons::Of(item, frame.clock, !known)})
            .first;
    if (known && Vector3Distance(rider.position, frame.target) < kPetalsShow) {
      frame.weather.Gather(rider.position, kWide, kTall, rider.color);
    }
  }
  Ridden& own = ridden->second;
  own.worn = true;
  const float formed = own.summons.Formed(frame.clock);
  if (formed <= 0.0f) {
    return;
  }
  // The mount takes the figure's place on the ground or in the water.
  rider.afloat = 0.0f;
  rider.position.y += std::max(rider.depth - kSwims, 0.0f);
  rider.slope = std::lerp(rider.slope, kNoseUp,
                          std::clamp(1.6f * rider.depth / kSwims, 0.0f, 1.0f));
  own.mount = rider;
  own.mount.dissolve =
      std::max(rider.dissolve, own.summons.Missing(frame.clock));
  all_.emplace_back(item, own.mount);
  if (formed > kGettingOnFrom) {
    Lift(rider, item, own.mount,
         Eased(std::min((formed - kGettingOnFrom) / kGettingOn, 1.0f)),
         frame.people);
  }
}

void Mounts::GetOff(Figure& rider, const Ridden& last, const Frame& frame) {
  const float off =
      (frame.clock - last.summons.left.value_or(frame.clock)) / kGettingOff;
  if (off >= 1.0f || rider.to == protocol::MOTION_DEAD) {
    return;
  }
  Figure under = last.mount;
  under.position = rider.position;
  under.yaw = rider.yaw;
  Lift(rider, last.summons.item, under, 1.0f - Eased(off), frame.people);
}

void Mounts::Lift(Figure& rider, uint32_t item, const Figure& mount,
                  float share, const Characters& people) {
  const Characters* looks = LooksOf(item);
  if (looks == nullptr) {
    return;
  }
  const Torso back = looks->TorsoOf(mount);
  if (share >= 1.0f) {
    const float barrel = looks->winged() ? kWingedBarrel : kBarrel;
    const float below = looks->winged() ? kWingedBelow : kBarrelBelow;
    const Vector3 lower{0.0f, kBarrel - below - barrel, 0.0f};
    backs_[Who(rider)] = {back.hips + lower, back.neck + lower, barrel};
  }
  const Vector3 seat = Vector3Lerp(back.hips, back.neck, kSaddleAlong);
  rider.riding = true;
  rider.seated = share;
  const Vector3 hips = people.TorsoOf(rider).hips;
  const Vector3 up{0.0f, kSaddle, 0.0f};
  rider.position = rider.position + Vector3Scale(seat - hips + up, share);
  rider.position.y += kSwingOver * std::sin(PI * share);
}

void Mounts::Leave(const Frame& frame) {
  for (auto& [who, last] : ridden_) {
    std::optional<float>& left = last.summons.left;
    if (!last.worn && !left) {
      left = frame.clock;
      if (last.mount.dissolve <= 0.0f) {
        frame.weather.Scatter(last.mount.position, kWide, kTall,
                              last.mount.color);
      }
    }
    if (left) {
      Figure mount = last.mount;
      mount.dissolve += (frame.clock - *left) / Animator::kCrumble;
      if (mount.dissolve < 1.0f) {
        all_.emplace_back(last.summons.item, mount);
      }
    }
    last.worn = false;
  }
  std::erase_if(ridden_, [&frame](const auto& entry) {
    return entry.second.summons.Gone(frame.clock);
  });
}

}  // namespace nanommo
