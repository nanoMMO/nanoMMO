#ifndef NANOMMO_COMMON_TERRAIN_LANDS_H_
#define NANOMMO_COMMON_TERRAIN_LANDS_H_

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "common/terrain/coordinate.h"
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
  /// Whether it's a tile of the joined world.
  bool joined = false;
  /// Terrain::middle() of that tile. 0, 0 for a separate land.
  Place middle = {};
};

struct Gate {
  /// `land` and `to` are indexes into Lands().
  int land = 0;
  /// In the world, as Terrain takes it.
  Place place;
  int to = 0;
  /// Yaw in radians of a player who arrives. Unset for one who keeps looking
  /// where they did.
  std::optional<float> facing = std::nullopt;
  /// Whether it's a platform with four pillars. The magic of a gate on a
  /// crossing or in a dungeon hangs over their paving.
  bool pillars = true;
};

struct LandTable {
  std::vector<Land> lands;
  std::vector<Gate> gates;
};

/// In the order of data/world.txtpb. New players start in the first.
const std::vector<Land>& Lands();

/// The content checks guarantee a gate in the opposite direction for each.
const std::vector<Gate>& Gates();

/// Of the separate lands, and with the tiles of the continent joined.
/// UseWorld() makes both.
void SetLands(LandTable apart, LandTable joined);

/// Picks the table of Lands() and Gates() for the process. A server decides it
/// once and tells its clients in World.joined. Each table stays where it is,
/// for the threads that build a land meanwhile.
void JoinLands(bool joined);

bool LandsAreJoined();

/// A position in the world from one around the middle of its land, as saves and
/// chat marks have it, and back. Exact, and the same for a separate land.
Position InWorld(int land, Position local);
Position InLand(int land, Position at);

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

/// The flag of players who have been to a joined land.
std::string ReachedFlag(const Land& land);

/// Whether a gate takes a player with these flags. One between two joined
/// lands opens once they've been to the land behind it.
bool Opens(const Gate& gate, const std::set<std::string>& flags);

/// First gate of the dungeon.
const Gate& WayOut(int dungeon);

/// Yaw of a player after the gate. The twin's facing, or else unchanged.
float ArrivalYaw(const Gate& gate, float yaw);

/// Arrival point in front of the twin gate, in the direction of ArrivalYaw().
Place Arrival(const Gate& gate, float yaw);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_LANDS_H_
