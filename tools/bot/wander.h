#ifndef NANOMMO_TOOLS_BOT_WANDER_H_
#define NANOMMO_TOOLS_BOT_WANDER_H_

#include <chrono>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "common/content/monsters.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/ground.h"
#include "common/terrain/lands.h"
#include "common/terrain/place.h"

namespace nanommo {

protocol::Input RandomDirection(std::mt19937& random);

std::chrono::milliseconds RandomHold(std::mt19937& random);

struct Trip {
  float to_x = 0.0f;
  float to_z = 0.0f;
  float closest = std::numeric_limits<float>::infinity();
  int stuck = 0;
  /// Meters. Arrival radius.
  float there = 3.0f;
  /// Index of the land that a gate at the end of the trip leads to.
  std::optional<uint32_t> through = std::nullopt;
};

/// Out of those that open with the player's flags, without the ones between
/// joined lands, which have a road. nullptr in a land without one.
const Gate* RandomGate(std::mt19937& random, int land,
                       const std::set<std::string>& flags = {});

/// To the gate, and through it on arrival.
Trip GateTrip(const Gate& gate);

/// Within 170 m of the land's center, or through the gate with a probability of
/// 1/5.
Trip RandomTrip(std::mt19937& random, const Gate* gate, Place center);

/// The lands next to this one in a joined world.
std::vector<int> LandsNextTo(int land);

/// The center of a land next to this one in a joined world, with a probability
/// of 1/5. nullopt otherwise, and for a separate land.
std::optional<Place> NextLand(std::mt19937& random, int land);

/// Meters. Inside the wall of the Meadows' town.
inline constexpr float kTownStroll = 14.0f;

/// Uniform over a disk of `reach` meters around the center.
Trip NearTrip(std::mt19937& random, float reach, Place center);

inline Trip TownTrip(std::mt19937& random, Place center) {
  return NearTrip(random, kTownStroll, center);
}

/// nullopt on arrival, or once it stops getting closer.
std::optional<protocol::Input> Travel(Trip& trip, float x, float z);

/// Clears a direction that leads into water too deep to stand in, or into lava.
/// A bot that is in there already keeps it.
void StayAshore(const WorldGround& ground, Position at, protocol::Input& keys);

/// Whether a jump now clears or lands on something low right ahead, or crosses
/// a stream.
bool JumpHelps(const WorldGround& ground, Position at,
               const protocol::Input& keys);

/// Meters. Safety margin around a monster's skill.
inline constexpr float kClear = 1.0f;

/// Direction out of a telegraphed skill, nullopt outside of one.
std::optional<protocol::Input> StepOut(
    const MonsterTable& table,
    const std::map<uint32_t, protocol::Monster>& monsters, float x, float z);

/// Direction out of a patch of corrupted ground, nullopt outside of one.
std::optional<protocol::Input> StepOut(
    const std::vector<protocol::Blight>& blights, float x, float z);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_WANDER_H_
