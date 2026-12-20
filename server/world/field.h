#ifndef NANOMMO_SERVER_WORLD_FIELD_H_
#define NANOMMO_SERVER_WORLD_FIELD_H_

#include <chrono>
#include <cstdint>
#include <map>

#include "absl/container/flat_hash_map.h"
#include "entt/entity/registry.hpp"

#include "common/content/campus.pb.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"
#include "server/world/walking.h"

namespace nanommo {

// Campus Martius units are EnTT entities. A warden has Monster, Holds, a
// neutral Side, a Contest of faction damage and a client id, a guardian the
// same with a faction's Side, and a tower Tower, Side and Contest.

/// The id the clients know a unit by, which is from the world's monsters' ids,
/// so that it goes to them as a monster, and is none of theirs.
struct Unit {
  uint32_t id = 0;
};

/// The standard a unit holds, by its id in the campus file.
struct Holds {
  uint32_t point = 0;
};

/// The faction a unit fights for, by its id, or 0 for the field's own, which
/// fights everyone.
struct Side {
  uint32_t faction = 0;
};

/// Whether a unit on the side fights a player sworn to the faction: the
/// field's own fights any, and a faction's the others'.
inline bool Fights(uint32_t side, uint32_t faction) {
  return side == 0 || faction != side;
}

/// What a faction's blows have taken from a unit, the step of its last, and
/// who of the faction struck it, by their id.
struct Taken {
  int health = 0;
  uint64_t last = 0;
  uint32_t player = 0;
};

/// What each faction's blows have taken from a unit since it was last whole,
/// by the faction's id: the threat table, summed for each faction as the
/// blows land, so that a player who's gone still counts for theirs.
struct Contest {
  std::map<uint32_t, Taken> by_faction;
};

/// The faction that took the most from the unit, which takes its standard
/// as it falls, or on a tie, whichever of them struck last, or 0 for none.
uint32_t Taker(const Contest& contest);

/// A unit whose health has run out: the faction it fell to, and how long
/// it's lain since.
struct Fallen {
  uint32_t faction = 0;
  std::chrono::nanoseconds lain{0};
};

/// A tower by a faction's base: its kind in the monsters file and its level,
/// where it stands, its health, and how long it's been since its last blow.
/// It doesn't move, think or fight back, so it's no Monster.
struct Tower {
  uint32_t kind = 0;
  int level = 0;
  Coordinate x;
  Coordinate z;
  int health = 0;
  int max_health = 0;
  std::chrono::nanoseconds quiet{0};
};

/// A tower that's fallen, which stays down until Campus Martius opens again.
struct Razed {};

/// The tower as the clients know it, a monster of its kind, by the id, at
/// full health or with none left, and as dead once it's razed.
protocol::Monster ToProtocol(uint32_t id, const Tower& tower, bool razed);

/// The walls round a lobby's middle, a wall per side between corners `size`
/// metres out, and its columns on their ring, or none for under three sides.
Built RoomOf(const campus::Room& room);

/// Whether Campus Martius holds its players in their lobbies, or fights.
enum class Phase { kLobby, kFight };

/// The field's units, as EnTT entities in a registry of their own, each
/// one's entity by the id the clients know it by, who holds each of its
/// standards, and each faction's score.
class Field {
 public:
  /// A fallen unit lies dead this long before its standard's next boss
  /// rises, so that its fall plays out on everyone's screen.
  static constexpr std::chrono::seconds kLies{5};

  /// A tower mends this long after its last blow, as a boss heals once its
  /// fight is over, so that blows struck far apart don't add up.
  static constexpr std::chrono::seconds kMends{60};

  /// What each thing taken adds to its taker's score: a rival killed, a
  /// standard, a tower, and the last tower of a base, which breaks it, that
  /// much more, so that going for them is worth several kills.
  static constexpr uint32_t kKillScore = 1;
  static constexpr uint32_t kStandardScore = 10;
  static constexpr uint32_t kTowerScore = 25;
  static constexpr uint32_t kBaseScore = 50;

  entt::registry& units() { return units_; }
  const entt::registry& units() const { return units_; }

  /// A new unit, which the clients will know by the id.
  entt::entity Make(uint32_t id);

  /// The unit the clients know by the id, or entt::null.
  entt::entity Find(uint32_t id) const;

  /// The unit goes, and its id with it.
  void Destroy(entt::entity unit);

  /// The faction that holds the standard, by its id, or 0 while its warden
  /// holds it still.
  uint32_t Holder(uint32_t point) const;
  void Hold(uint32_t point, uint32_t faction) { holders_[point] = faction; }
  /// The standards factions hold, by their ids.
  const std::map<uint32_t, uint32_t>& holders() const { return holders_; }

  /// How many towers each faction with any has standing, by its id.
  std::map<uint32_t, uint32_t> Standing() const;

  /// Each faction's score since Campus Martius opened, by its id.
  const std::map<uint32_t, uint32_t>& score() const { return score_; }
  void Score(uint32_t faction, uint32_t points) { score_[faction] += points; }

  /// Whether the lobbies last, or the fight's started, which an opening
  /// without lobbies starts with.
  Phase phase() const { return phase_; }
  void set_phase(Phase phase) { phase_ = phase; }

 private:
  entt::registry units_;
  absl::flat_hash_map<uint32_t, entt::entity> by_id_;
  std::map<uint32_t, uint32_t> holders_;
  std::map<uint32_t, uint32_t> score_;
  Phase phase_ = Phase::kFight;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_FIELD_H_
