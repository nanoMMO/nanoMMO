#include "server/world/strolls.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <random>
#include <tuple>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"

#include "server/world/npcs.h"

namespace nanommo {

namespace {

// Meters between a stop and the end of the path to it, at most.
constexpr float kMissed = 0.3f;

// Radians that a player goes round an NPC before it turns after them.
constexpr float kFollows = 0.2f;

// Share of a rest by which it can last longer.
constexpr float kLonger = 0.5f;

// Meters past kTalkReach within which an NPC keeps facing a player.
constexpr float kLetsGo = 2.0f;

float Apart(float a, float b) {
  return std::abs(std::remainder(a - b, 2.0f * std::numbers::pi_v<float>));
}

void SetOff(Npc& npc) {
  const Position& to = npc.round[npc.next].at;
  npc.walks = true;
  if (to.x != npc.x || to.z != npc.z) {
    npc.heading = std::atan2(to.x - npc.x, to.z - npc.z);
  }
  npc.yaw = npc.heading;
}

void Rest(Npc& npc, const Corner& corner, std::mt19937& random) {
  std::uniform_real_distribution<float> longer(1.0f, 1.0f + kLonger);
  npc.walks = false;
  npc.rest = std::chrono::duration_cast<std::chrono::nanoseconds>(
      corner.rest * longer(random));
  npc.heading = corner.yaw.value_or(npc.heading);
  npc.yaw = npc.heading;
}

void Walk(Npc& npc, float step, std::mt19937& random) {
  const Corner& corner = npc.round[npc.next];
  const float dx = corner.at.x - npc.x;
  const float dz = corner.at.z - npc.z;
  const float distance = std::hypot(dx, dz);
  if (distance > step) {
    MoveTo(npc, {.x = npc.x + dx / distance * step,
                 .z = npc.z + dz / distance * step,
                 .storey = npc.storey});
    return;
  }
  MoveTo(npc, corner.at);
  npc.next = (npc.next + 1) % npc.round.size();
  if (corner.rest > std::chrono::nanoseconds::zero()) {
    Rest(npc, corner, random);
  } else {
    SetOff(npc);
  }
}

void Go(Npc& npc, const Player* with, std::chrono::nanoseconds time,
        std::mt19937& random) {
  if (npc.with != 0) {
    npc.stays -= time;
    const bool near =
        with != nullptr && with->storey == npc.storey &&
        std::hypot(with->x - npc.x, with->z - npc.z) < kTalkReach + kLetsGo;
    if (near && npc.stays > std::chrono::nanoseconds::zero()) {
      const float yaw = std::atan2(with->x - npc.x, with->z - npc.z);
      if (npc.heeds != npc.with || Apart(yaw, npc.yaw) > kFollows) {
        npc.yaw = yaw;
      }
      npc.heeds = npc.with;
      npc.walks = false;
      return;
    }
    npc.with = 0;
    npc.heeds = 0;
    npc.yaw = npc.heading;
  }
  if (npc.round.empty()) {
    return;
  }
  if (npc.rest > std::chrono::nanoseconds::zero()) {
    npc.rest -= time;
    return;
  }
  if (!npc.walks) {
    SetOff(npc);
  }
  Walk(npc, npc.pace * std::chrono::duration<float>(time).count(), random);
}

/// The corners of a path that ends at a place, or none.
std::vector<Position> WayBetween(const Position& from, const Position& to,
                                 const Terrain& terrain, Paths& paths) {
  std::vector<Position> way = paths.Route(terrain, from, to);
  if (!way.empty() &&
      (way.back().storey != to.storey ||
       std::hypot(way.back().x - to.x, way.back().z - to.z) > kMissed)) {
    way.clear();
  }
  return way;
}

}  // namespace

absl::StatusOr<std::vector<Corner>> RoundOf(const npcs::Spawn& spawn,
                                            const Terrain& terrain,
                                            Paths& paths) {
  const auto place_at = [&](float x, float z, float yaw) {
    npcs::Spawn moved = spawn;
    moved.set_x(spawn.x() + x);
    moved.set_z(spawn.z() + z);
    moved.set_yaw(yaw);
    return PlaceOf(terrain, moved);
  };
  std::vector<Corner> round;
  const NpcPlace home = place_at(0.0f, 0.0f, spawn.yaw());
  Position from{.x = home.x, .z = home.z, .storey = home.storey};
  const auto go = [&](const NpcPlace& place, std::optional<float> yaw,
                      uint32_t rest_ms) {
    const Position to{.x = place.x, .z = place.z, .storey = place.storey};
    if (!terrain.Walkable(to)) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ground isn't walkable at ", place.x, ", ", place.z));
    }
    // Near a wall, the samples of a line can miss it one way alone.
    if (!paths.Straight(terrain, from, to) &&
        !paths.Straight(terrain, to, from)) {
      std::vector<Position> way = WayBetween(from, to, terrain, paths);
      if (way.empty()) {
        // A search leaves a place beside a wall that it can't go up to.
        way = WayBetween(to, from, terrain, paths);
        if (way.empty()) {
          return absl::InvalidArgumentError(
              absl::StrCat("no path goes to ", place.x, ", ", place.z));
        }
        std::reverse(way.begin(), way.end() - 1);
      }
      for (std::size_t i = 0; i + 1 < way.size(); ++i) {
        round.push_back({.at = way[i]});
      }
    }
    round.push_back(
        {.at = to, .rest = std::chrono::milliseconds(rest_ms), .yaw = yaw});
    from = to;
    return absl::OkStatus();
  };
  for (const npcs::Stop& stop : spawn.route().stops()) {
    const NpcPlace place = place_at(stop.x(), stop.z(), stop.yaw());
    const absl::Status went =
        go(place, stop.has_yaw() ? std::optional(place.yaw) : std::nullopt,
           stop.rest_ms());
    if (!went.ok()) {
      return went;
    }
  }
  if (!round.empty()) {
    const absl::Status went = go(home, home.yaw, spawn.route().rest_ms());
    if (!went.ok()) {
      return went;
    }
  }
  return round;
}

void Stroll(Npc& npc, const Player* with, std::chrono::nanoseconds time,
            std::mt19937& random) {
  const auto told = [&npc] {
    return std::tuple(npc.walks, npc.next, npc.yaw, npc.heeds);
  };
  const auto before = told();
  Go(npc, with, time, random);
  npc.news = told() != before;
}

}  // namespace nanommo
