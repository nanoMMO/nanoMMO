#ifndef NANOMMO_COMMON_TERRAIN_LANDS_H_
#define NANOMMO_COMMON_TERRAIN_LANDS_H_

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "common/terrain/terrain.h"

namespace nanommo {

struct Land {
  std::string name;
  /// Added to the world's seed.
  uint32_t seed = 0;
  /// Each player who goes in gets a copy of their own.
  bool dungeon = false;
  /// Campus Martius, on a server of its own.
  bool battle = false;
  bool minimap = true;
  /// Goes without a "the" before its name.
  bool proper = false;
};

struct Gate {
  /// `land` and `to` are places in Lands().
  int land = 0;
  Place place;
  int to = 0;
};

/// In the world file's order, the first being where new players start.
const std::vector<Land>& Lands();

/// The content checks that each gate has a twin leading back.
const std::vector<Gate>& Gates();

void SetLands(std::vector<Land> lands, std::vector<Gate> gates);

/// By its place in Lands().
int BattleLand();

/// In meters.
constexpr float kGateRadius = 1.0f;

/// In meters past the edge of a gate, for players not to arrive inside it.
constexpr float kArrival = 3.0f;

/// In meters from a gate's middle along x and z, and round each pillar.
constexpr float kGatePillars = 3.0f;
constexpr float kGatePillarRadius = 0.48f;

/// The first land's place for a name that isn't there.
int LandNamed(std::string_view name);

bool IsLand(std::string_view name);

bool InGate(const Gate& gate, float x, float z);

/// The gate in the other land that leads back.
const Gate& Twin(const Gate& gate);

/// The dungeon's first gate.
const Gate& WayOut(int dungeon);

/// Past the middle of the gate's twin, the way the player was facing.
Place Arrival(const Gate& gate, float yaw);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_LANDS_H_
