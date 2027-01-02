#include "tools/bot/wander.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numbers>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <vector>

#include "common/protocol/positions.h"
#include "common/terrain/terrain.h"
#include "common/terrain/tiles.h"
#include "server/world/walking.h"

namespace nanommo {

namespace {

constexpr float kReach = 170.0f;
constexpr int kStuck = 3;
constexpr float kThroughTheGate = 0.2f;
constexpr double kOverASeam = 0.2;

// Meters ahead of the last known position, for a round trip at a run.
constexpr std::array<float, 3> kAhead = {0.6f, 1.2f, 1.8f};

// Meters ahead that something low is jumped from, and the share of a jump's
// height and length to count on.
constexpr float kNear = 0.7f;
constexpr float kShort = 0.8f;

}  // namespace

protocol::Input RandomDirection(std::mt19937& random) {
  std::uniform_int_distribution<int> key(-1, 1);
  protocol::Input input;
  input.set_x(static_cast<float>(key(random)));
  input.set_z(static_cast<float>(key(random)));
  std::bernoulli_distribution shift(1.0 / 3.0);
  input.set_run(shift(random));
  return input;
}

std::chrono::milliseconds RandomHold(std::mt19937& random) {
  std::uniform_int_distribution<int> ms(500, 3000);
  return std::chrono::milliseconds(ms(random));
}

const Gate* RandomGate(std::mt19937& random, int land,
                       const std::set<std::string>& flags) {
  std::vector<const Gate*> gates;
  for (const Gate& gate : Gates()) {
    // A joined land is reached by road.
    const bool by_road = Lands()[land].joined && Lands()[gate.to].joined;
    if (gate.land == land && !by_road && Opens(gate, flags)) {
      gates.push_back(&gate);
    }
  }
  // Campus Martius has no gates.
  if (gates.empty()) {
    return nullptr;
  }
  return gates[std::uniform_int_distribution<std::size_t>(
      0, gates.size() - 1)(random)];
}

Trip GateTrip(const Gate& gate) {
  return {.to_x = gate.place.x,
          .to_z = gate.place.z,
          .there = kPassageReach / 2,
          .through = static_cast<uint32_t>(gate.to)};
}

Trip RandomTrip(std::mt19937& random, const Gate* gate, Place center) {
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  if (unit(random) < kThroughTheGate && gate != nullptr) {
    return GateTrip(*gate);
  }
  const float angle = 2.0f * std::numbers::pi_v<float> * unit(random);
  // sqrt for a uniform distribution over the disk.
  const float distance = kReach * std::sqrt(unit(random));
  return {.to_x = center.x + distance * std::cos(angle),
          .to_z = center.z + distance * std::sin(angle)};
}

std::vector<int> LandsNextTo(int land) {
  const Land& here = Lands()[land];
  std::vector<int> next;
  for (int i = 0; here.joined && i < std::ssize(Lands()); ++i) {
    const Land& other = Lands()[i];
    if (other.joined &&
        std::hypot(other.middle.x - here.middle.x,
                   other.middle.z - here.middle.z) == kTileSize) {
      next.push_back(i);
    }
  }
  return next;
}

std::optional<Place> NextLand(std::mt19937& random, int land) {
  if (!std::bernoulli_distribution(kOverASeam)(random)) {
    return std::nullopt;
  }
  const std::vector<int> next = LandsNextTo(land);
  if (next.empty()) {
    return std::nullopt;
  }
  return Lands()[next[std::uniform_int_distribution<std::size_t>(
                     0, next.size() - 1)(random)]]
      .middle;
}

Trip NearTrip(std::mt19937& random, float reach, Place center) {
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  const float angle = 2.0f * std::numbers::pi_v<float> * unit(random);
  const float distance = reach * std::sqrt(unit(random));
  return {.to_x = center.x + distance * std::cos(angle),
          .to_z = center.z + distance * std::sin(angle),
          .there = 1.5f};
}

std::optional<protocol::Input> Travel(Trip& trip, float x, float z) {
  const float dx = trip.to_x - x;
  const float dz = trip.to_z - z;
  const float distance = std::hypot(dx, dz);
  if (distance < trip.there) {
    return std::nullopt;
  }
  if (distance < trip.closest - 0.5f) {
    trip.closest = distance;
    trip.stuck = 0;
  } else if (++trip.stuck >= kStuck) {
    return std::nullopt;
  }
  protocol::Input input;
  input.set_x(dx / distance);
  input.set_z(dz / distance);
  input.set_run(true);
  return input;
}

void StayAshore(const WorldGround& ground, Position at, protocol::Input& keys) {
  const float length = std::hypot(keys.x(), keys.z());
  const auto barred = [&ground](Position where) {
    const Terrain& terrain = ground.At(where);
    return terrain.shape().liquid.lava() ? terrain.Depth(where) > 0.0f
                                         : terrain.Swims(where);
  };
  if (length <= 0.0f || at.storey != 0 || barred(at)) {
    return;
  }
  for (const float ahead : kAhead) {
    if (barred({.x = at.x + ahead * keys.x() / length,
                .z = at.z + ahead * keys.z() / length})) {
      keys.set_x(0.0f);
      keys.set_z(0.0f);
      return;
    }
  }
}

bool JumpHelps(const WorldGround& ground, Position at,
               const protocol::Input& keys) {
  const Terrain& terrain = ground.At(at);
  const JumpRules& rules = terrain.shape().jump;
  const float length = std::hypot(keys.x(), keys.z());
  if (length <= 0.0f || rules.height <= 0.0f || Terrain::Aloft(at) ||
      terrain.Swims(at)) {
    return false;
  }
  const auto ahead = [&](float metres) {
    return Position{.x = at.x + metres * keys.x() / length,
                    .z = at.z + metres * keys.z() / length,
                    .storey = at.storey};
  };
  const Position near = ahead(kNear);
  const Terrain& next = ground.At(near);
  if (next.Swims(near)) {
    const float seconds = std::sqrt(2.0f * rules.height / rules.rising) +
                          std::sqrt(2.0f * rules.height / rules.falling);
    const Position bank =
        ahead(kShort * seconds * (keys.run() ? kRunSpeed : kWalkSpeed));
    const Terrain& over = ground.At(bank);
    return over.Walkable(bank) && !over.Swims(bank);
  }
  if (next.Walkable(near)) {
    return false;
  }
  const std::optional<Room> room = next.RoomAt(
      near.storey, near.x, near.z, terrain.Level(at) + kShort * rules.height);
  return room && room->under > room->rest;
}

std::optional<protocol::Input> StepOut(
    const MonsterTable& table,
    const std::map<uint32_t, protocol::Monster>& monsters, float x, float z) {
  for (const protocol::Monster& monster : std::views::values(monsters)) {
    const auto kind = table.kinds.find(monster.kind());
    if (monster.motion() != protocol::MOTION_SKILL ||
        kind == table.kinds.end()) {
      continue;
    }
    const auto skill = std::ranges::find(kind->second.skills(), monster.skill(),
                                         &monsters::Skill::id);
    if (skill == kind->second.skills().end()) {
      continue;
    }
    monsters::Skill clear = *skill;
    clear.set_size(skill->size() + kClear);
    if (!InShape(clear, {.x = monster.drawn_x(), .z = monster.drawn_z()},
                 monster.yaw(), {.x = x, .z = z})) {
      continue;
    }
    // Exit through the far end of a cone, or the side if that is closer.
    const float dx = x - monster.drawn_x();
    const float dz = z - monster.drawn_z();
    const float away = std::hypot(dx, dz);
    float out_x = away > 0.0f ? dx / away : 1.0f;
    float out_z = away > 0.0f ? dz / away : 0.0f;
    if (skill->shape() == monsters::CONE && skill->arc() < 180.0f) {
      const float ahead_x = std::sin(monster.yaw());
      const float ahead_z = std::cos(monster.yaw());
      const float along = dx * ahead_x + dz * ahead_z;
      const float across = dx * ahead_z - dz * ahead_x;
      const float half =
          skill->arc() / 2.0f * std::numbers::pi_v<float> / 180.0f;
      const float to_side = along * std::tan(half) - std::abs(across);
      if (to_side < skill->size() - away) {
        const float side = across >= 0.0f ? 1.0f : -1.0f;
        out_x = side * ahead_z;
        out_z = -side * ahead_x;
      }
    }
    protocol::Input input;
    input.set_x(out_x);
    input.set_z(out_z);
    input.set_run(true);
    return input;
  }
  return std::nullopt;
}

std::optional<protocol::Input> StepOut(
    const std::vector<protocol::Blight>& blights, float x, float z) {
  for (const protocol::Blight& patch : blights) {
    const float dx = x - Metres(patch.x_cm());
    const float dz = z - Metres(patch.z_cm());
    const float away = std::hypot(dx, dz);
    if (away < Metres(static_cast<int32_t>(patch.radius_cm()))) {
      protocol::Input input;
      input.set_x(away > 0.0f ? dx / away : 1.0f);
      input.set_z(away > 0.0f ? dz / away : 0.0f);
      input.set_run(true);
      return input;
    }
  }
  return std::nullopt;
}

}  // namespace nanommo
