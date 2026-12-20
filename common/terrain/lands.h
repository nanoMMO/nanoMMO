#ifndef NANOMMO_COMMON_TERRAIN_LANDS_H_
#define NANOMMO_COMMON_TERRAIN_LANDS_H_

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "common/terrain/terrain.h"

namespace nanommo {

/// A land's identity, from its entry in the content's world file
/// (data/world.txtpb), which also says what its island is like, its biome and
/// what stands on it.
struct Land {
  std::string name;
  /// Added to the world's seed, so that each land has an island of its own.
  uint32_t seed = 0;
  /// Whether each player who goes in gets a copy of the land of their own,
  /// in place of the one copy that everyone in the world shares.
  bool dungeon = false;
  /// Whether the factions fight there, on a server of its own, its world's
  /// Campus Martius, while it's open.
  bool battle = false;
  /// Whether the minimap and the map show it.
  bool minimap = true;
};

/// A ring of stones in a land, which takes players to another.
struct Gate {
  /// Where it stands, and the land it takes players to, by their places in
  /// Lands().
  int land = 0;
  Place place;
  int to = 0;
};

/// The world's lands, in the order of the world file, which the server and the
/// client agree on, as the server tells a client its land by its place here.
/// The first is where new players start. Empty until the content is read,
/// which sets them (UseWorld, common/content/world.h).
const std::vector<Land>& Lands();

/// All lands' gates. The content checks that each gate has a twin in the land
/// it leads to, which leads back, and that each dungeon has a gate.
const std::vector<Gate>& Gates();

/// For the content, once its world file is read and checked.
void SetLands(std::vector<Land> lands, std::vector<Gate> gates);

/// Where the factions fight, by its place in Lands(), which the content checks
/// that there is.
int BattleLand();

/// In metres from the middle of a gate.
constexpr float kGateRadius = 1.0f;

/// Past the edge of a gate, so that players don't arrive inside it.
constexpr float kArrival = 3.0f;

/// In metres, how far a gate's four pillars stand from its middle along x and
/// along z, and how far round each one players are kept out.
constexpr float kGatePillars = 3.0f;
constexpr float kGatePillarRadius = 0.48f;

/// Its place in the list, or the first land's for a name that isn't there.
int LandNamed(std::string_view name);

bool IsLand(std::string_view name);

bool InGate(const Gate& gate, float x, float z);

/// The gate in the land this one takes you to, which leads back.
const Gate& Twin(const Gate& gate);

/// The dungeon's way out: its first gate.
const Gate& WayOut(int dungeon);

/// Where a player who goes through the gate comes out: past the middle of its
/// twin, the way they were facing, so that they walk on out of it.
Place Arrival(const Gate& gate, float yaw);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_LANDS_H_
