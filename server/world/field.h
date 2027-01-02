#ifndef NANOMMO_SERVER_WORLD_FIELD_H_
#define NANOMMO_SERVER_WORLD_FIELD_H_

#include <chrono>
#include <cstdint>
#include <map>

#include "absl/container/flat_hash_map.h"
#include "entt/entity/registry.hpp"

#include "common/content/campus.pb.h"
#include "common/content/monsters.pb.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"
#include "server/world/units.h"
#include "server/world/walking.h"

namespace nanommo {

// EnTT components of the units.

/// From the monster id space, since clients see these units as monsters.
struct Unit {
  uint32_t id = 0;
};

struct Holds {
  uint32_t point = 0;
};

/// Faction id. 0 is neutral and hostile to all.
struct Side {
  uint32_t faction = 0;
};

inline bool Fights(uint32_t side, uint32_t faction) {
  return side == 0 || faction != side;
}

/// Damage dealt by one faction, with the step and the player of the last hit.
struct Taken {
  int health = 0;
  uint64_t last = 0;
  uint32_t player = 0;
};

/// By faction, so damage still counts after a player leaves.
struct Contest {
  std::map<uint32_t, Taken> by_faction;
};

/// Faction with the most damage, or 0 if none. The latest hit breaks a tie.
uint32_t Taker(const Contest& contest);

struct Fallen {
  uint32_t faction = 0;
  std::chrono::nanoseconds lain{0};
};

struct Tower {
  uint32_t kind = 0;
  int level = 0;
  Coordinate x;
  Coordinate z;
  int storey = 0;
  /// As a monster's.
  float girth = 0.0f;
  int health = 0;
  int max_health = 0;
  std::chrono::nanoseconds quiet{0};
  /// Players who hit it, and the time left to throw at each.
  std::map<uint32_t, std::chrono::nanoseconds> attackers;
  /// Player that it throws at, or 0, and the time into the throw.
  uint32_t target = 0;
  std::chrono::nanoseconds into{0};
  float yaw = 0.0f;
};

inline Position At(const Tower& tower) {
  return {.x = tower.x, .z = tower.z, .storey = tower.storey};
}

Tower TowerOf(const monsters::Kind& kind, Position at);

/// Of a small guardian, see Broods.
struct Spawned {
  /// The standards that it came from and marches to, which is 0 for none.
  uint32_t point = 0;
  uint32_t goal = 0;
  /// The place among those of the standard, from 0. They stand side by side at
  /// both ends of the way.
  uint32_t place = 0;
  /// Time to live, and the time since it fell.
  std::chrono::nanoseconds left{0};
  std::chrono::nanoseconds lain{0};
  /// By Scene::clock(). It looks for a way from then on.
  std::chrono::nanoseconds search_at{0};
};

/// Tag for a destroyed tower, which stays down until Campus Martius reopens, or
/// for a broken barrier.
struct Razed {};

/// Of a Tower that is the barrier of a standard, see Barriers.
struct Shields {
  uint32_t point = 0;
};

/// In the format of a monster.
protocol::Monster ToProtocol(uint32_t id, const Tower& tower, bool razed);

/// One wall per side, corners at `size` meters, and the columns in rows along
/// the walls. Empty for fewer than 3 sides.
Built RoomOf(const campus::Room& room);

enum class Phase { kLobby, kFight };

class Field {
 public:
  /// Time a dead boss stays, for the death animation.
  static constexpr std::chrono::seconds kLies{5};

  /// A tower without a hit for this long is restored to full health.
  static constexpr std::chrono::seconds kMends{60};

  /// A tower throws at a player until this long after their last hit.
  static constexpr std::chrono::seconds kAnswers{6};

  static constexpr uint32_t kKillScore = 1;
  static constexpr uint32_t kStandardScore = 10;
  static constexpr uint32_t kTowerScore = 25;
  static constexpr uint32_t kBaseScore = 50;

  entt::registry& units() { return units_; }
  const entt::registry& units() const { return units_; }

  entt::entity Make(uint32_t id);
  entt::entity Add(uint32_t id, Tower tower, uint32_t faction);

  entt::entity Find(uint32_t id) const;

  void Destroy(entt::entity unit);

  /// Faction id, or 0 while the neutral warden holds it.
  uint32_t Holder(uint32_t point) const;
  void Hold(uint32_t point, uint32_t faction) { holders_[point] = faction; }
  const std::map<uint32_t, uint32_t>& holders() const { return holders_; }

  /// Towers left by faction, without the barriers.
  std::map<uint32_t, uint32_t> Standing() const;

  /// The boss of a standard, or nullptr.
  const Monster* Boss(uint32_t point) const;

  /// The standing barrier of a standard, or entt::null.
  entt::entity Barrier(uint32_t point) const;

  /// What a blow aimed at a unit lands on. The barrier for a boss behind one,
  /// and `id` for the others.
  uint32_t InFrontOf(uint32_t id) const;

  const std::map<uint32_t, uint32_t>& score() const { return score_; }
  void Score(uint32_t faction, uint32_t points) { score_[faction] += points; }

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
