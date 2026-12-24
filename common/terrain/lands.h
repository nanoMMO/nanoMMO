#ifndef NANOMMO_COMMON_TERRAIN_LANDS_H_
#define NANOMMO_COMMON_TERRAIN_LANDS_H_

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "common/terrain/terrain.h"

namespace nanommo {

struct Land {
  std::string name;
  /// Added to the world seed.
  uint32_t seed = 0;
  /// Instanced per player.
  bool dungeon = false;
  /// Campus Martius, hosted by a separate server.
  bool battle = false;
  bool minimap = true;
  /// A proper name, written without "the".
  bool proper = false;
};

struct Gate {
  /// `land` and `to` are indexes into Lands().
  int land = 0;
  Place place;
  int to = 0;
  /// Direction of the crossing's center as a player's yaw, in radians. Unset
  /// for a gate without a crossing.
  std::optional<float> facing = std::nullopt;
};

/// In the order of data/world.txtpb. New players start in the first.
const std::vector<Land>& Lands();

/// The content checks guarantee a gate in the opposite direction for each.
const std::vector<Gate>& Gates();

void SetLands(std::vector<Land> lands, std::vector<Gate> gates);

/// Index into Lands(), or -1.
int BattleLand();

/// Meters.
constexpr float kGateRadius = 1.0f;

/// Meters from a gate's center within which a client offers the way through.
constexpr float kPassageReach = 2.5f;

/// Meters that the server adds to it, since a client is ahead of the server.
constexpr float kPassageLead = 1.0f;

/// Meters past the twin gate's center, beyond kPassageReach.
constexpr float kArrival = 3.0f;

/// Meters. Offset of the four pillars from the center, their radius, and their
/// height with the crystal.
constexpr float kGatePillars = 3.0f;
constexpr float kGatePillarRadius = 0.48f;
constexpr float kGatePillarTop = 4.75f;

/// Index into Lands(), or 0 for an unknown name.
int LandNamed(std::string_view name);

bool IsLand(std::string_view name);

/// The gate from one land to another, or nullptr.
const Gate* GateBetween(int land, int to);

/// The closest gate of a land within reach meters, or nullptr.
const Gate* GateInReach(int land, float x, float z,
                        float reach = kPassageReach);

/// The gate in the other land that leads back.
const Gate& Twin(const Gate& gate);

/// First gate of the dungeon.
const Gate& WayOut(int dungeon);

/// Yaw of a player after the gate. The twin's facing, or else unchanged.
float ArrivalYaw(const Gate& gate, float yaw);

/// Arrival point in front of the twin gate, in the direction of ArrivalYaw().
Place Arrival(const Gate& gate, float yaw);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_LANDS_H_
