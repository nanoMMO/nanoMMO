#include "server/world/broods.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

#include "common/content/campus.h"
#include "server/world/field.h"
#include "server/world/monsters.h"
#include "server/world/scene.h"
#include "server/world/units.h"
#include "server/world/walking.h"

namespace nanommo {

namespace {

// Of the girth of a barrier, clear of the corners of the hexagon.
constexpr float kRing = 1.35f;

// Radians between two on the ring.
constexpr float kApart = 0.3f;

// Meters to the end of the way that count as arrived.
constexpr float kThere = 4.0f;

// Before a way is searched again, for one that got stuck or was in a fight.
constexpr std::chrono::seconds kSearchAgain{2};

}  // namespace

void Broods::Step(std::chrono::nanoseconds time, Paths& paths) {
  if (scene_.content().campus.brood().kind() == 0) {
    return;
  }
  Age(time);
  Release(time);
  Lead(paths);
  KeepOut();
}

void Broods::Release(std::chrono::nanoseconds time) {
  const std::chrono::seconds every(scene_.content().campus.brood().every_s());
  for (const campus::Point& point : scene_.content().campus.points()) {
    const uint32_t faction = field_.Holder(point.id());
    const Monster* guardian = field_.Boss(point.id());
    const auto next = next_.try_emplace(point.id(), every).first;
    if (faction == 0 || guardian == nullptr ||
        guardian->motion == Motion::kDead) {
      next->second = every;
      continue;
    }
    next->second -= time;
    if (next->second <= std::chrono::nanoseconds::zero()) {
      next->second = every;
      Send(point, faction);
    }
  }
}

void Broods::Send(const campus::Point& from, uint32_t faction) {
  const campus::Brood& brood = scene_.content().campus.brood();
  const auto kind = scene_.content().monsters.kinds.find(brood.kind());
  if (kind == scene_.content().monsters.kinds.end()) {
    return;
  }
  entt::registry& units = field_.units();
  std::vector<bool> taken(brood.most());
  units.view<const Monster, const Spawned>().each(
      [&](const Monster& small, const Spawned& spawned) {
        if (spawned.point == from.id() && small.motion != Motion::kDead) {
          taken[spawned.place] = true;
        }
      });
  const Position middle{.x = from.x(), .z = from.z(), .storey = from.storey()};
  const campus::Point* goal = GoalOf(faction, middle);
  // Towards the middle of the field where the faction holds all of them.
  const Place towards =
      goal != nullptr ? Place{.x = goal->x(), .z = goal->z()} : Place{};
  uint32_t sent = 0;
  for (uint32_t place = 0; place < brood.most() && sent < brood.count();
       ++place) {
    if (taken[place]) {
      continue;
    }
    ++sent;
    const Position at = AtTheRing(from, towards, place);
    Monster small = MonsterOf(kind->second, at.x, at.z, at.storey);
    small.home_x = at.x;
    small.home_z = at.z;
    small.home_storey = at.storey;
    small.health = small.max_health;
    small.rest = RandomRest(small, scene_.rng());
    small.yaw = std::atan2(at.x - middle.x, at.z - middle.z);
    const entt::entity unit = field_.Make(scene_.NextUnit());
    units.emplace<Monster>(unit, std::move(small));
    units.emplace<Side>(unit, faction);
    units.emplace<Contest>(unit);
    units.emplace<Spawned>(
        unit, Spawned{.point = from.id(),
                      .place = place,
                      .left = std::chrono::seconds(brood.lasts_s())});
  }
}

void Broods::Age(std::chrono::nanoseconds time) {
  std::vector<entt::entity> gone;
  field_.units().view<Monster, Spawned, const Side>().each(
      [&](entt::entity unit, Monster& small, Spawned& spawned,
          const Side& side) {
        if (small.motion == Motion::kDead) {
          spawned.lain += time;
          if (spawned.lain >= Field::kLies) {
            gone.push_back(unit);
          }
          return;
        }
        spawned.left -= time;
        if (spawned.left <= std::chrono::nanoseconds::zero() ||
            field_.Holder(spawned.point) != side.faction) {
          small.health = 0;
          small.motion = Motion::kDead;
        }
      });
  for (const entt::entity unit : gone) {
    field_.Destroy(unit);
  }
}

void Broods::Lead(Paths& paths) {
  bool searched = false;
  for (auto [unit, small, spawned, side] :
       field_.units().view<Monster, Spawned, const Side>().each()) {
    const auto now = scene_.clock();
    if (small.motion == Motion::kDead || small.prey != 0 || small.evading) {
      continue;
    }
    const bool taken =
        spawned.goal != 0 && field_.Holder(spawned.goal) == side.faction;
    if (taken) {
      small.march.clear();
      spawned.goal = 0;
    }
    if (searched || !small.march.empty() || now < spawned.search_at) {
      continue;
    }
    const Position at = At(small);
    const campus::Point* goal = GoalOf(side.faction, at);
    if (goal == nullptr) {
      continue;
    }
    const Position to = AtTheRing(*goal, PlaceOf(at), spawned.place);
    spawned.goal = goal->id();
    spawned.search_at = now + kSearchAgain;
    if (DistanceBetween(at, to) > kThere) {
      small.march = paths.Route(scene_.ground(), at, to);
      searched = true;
    }
  }
}

void Broods::KeepOut() {
  field_.units().view<Monster, const Spawned>().each(
      [&](Monster& small, const Spawned&) {
        for (const Column& column : scene_.built().columns) {
          MoveTo(small, Outside(column, At(small)));
        }
      });
}

const campus::Point* Broods::GoalOf(uint32_t faction, Position from) const {
  const campus::Point* goal = nullptr;
  float nearest = std::numeric_limits<float>::max();
  for (const campus::Point& point : scene_.content().campus.points()) {
    const float away =
        std::hypot(point.x() - from.x.metres(), point.z() - from.z.metres());
    if (field_.Holder(point.id()) != faction && away < nearest) {
      goal = &point;
      nearest = away;
    }
  }
  return goal;
}

Position Broods::AtTheRing(const campus::Point& point, Place towards,
                           uint32_t place) const {
  const auto& kinds = scene_.content().monsters.kinds;
  const auto barrier = kinds.find(point.barrier());
  const auto guard =
      barrier != kinds.end() ? barrier : kinds.find(point.guardian());
  const float out =
      guard != kinds.end() ? kRing * guard->second.fight().girth() : 0.0f;
  const float beside =
      static_cast<float>(place) -
      0.5f * static_cast<float>(scene_.content().campus.brood().most() - 1);
  const float angle = std::atan2(towards.x - point.x(), towards.z - point.z()) +
                      kApart * beside;
  return {.x = point.x() + out * std::sin(angle),
          .z = point.z() + out * std::cos(angle),
          .storey = point.storey()};
}

}  // namespace nanommo
