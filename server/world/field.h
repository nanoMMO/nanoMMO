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

// The units are EnTT entities, and these are their components.

/// One of the world's monster ids, as clients get units as monsters.
struct Unit {
  uint32_t id = 0;
};

struct Holds {
  uint32_t point = 0;
};

/// By its id, or 0 for the field's own, which fights everyone.
struct Side {
  uint32_t faction = 0;
};

inline bool Fights(uint32_t side, uint32_t faction) {
  return side == 0 || faction != side;
}

/// What a faction has taken from a unit, and its last blow's step and player.
struct Taken {
  int health = 0;
  uint64_t last = 0;
  uint32_t player = 0;
};

/// Kept by faction, for a player who's gone to count still.
struct Contest {
  std::map<uint32_t, Taken> by_faction;
};

/// The faction that took the most, or on a tie struck last, or 0 for none.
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
  int health = 0;
  int max_health = 0;
  std::chrono::nanoseconds quiet{0};
};

/// A tower that's fallen, which stays down until Campus Martius opens again.
struct Razed {};

/// As the clients get it, as a monster.
protocol::Monster ToProtocol(uint32_t id, const Tower& tower, bool razed);

/// A wall per side, with its corners `size` meters out. None under 3 sides.
Built RoomOf(const campus::Room& room);

enum class Phase { kLobby, kFight };

class Field {
 public:
  /// Long enough for its fall to play out on the screens.
  static constexpr std::chrono::seconds kLies{5};

  /// Since its last blow, or blows struck far apart would add up.
  static constexpr std::chrono::seconds kMends{60};

  static constexpr uint32_t kKillScore = 1;
  static constexpr uint32_t kStandardScore = 10;
  static constexpr uint32_t kTowerScore = 25;
  static constexpr uint32_t kBaseScore = 50;

  entt::registry& units() { return units_; }
  const entt::registry& units() const { return units_; }

  entt::entity Make(uint32_t id);

  entt::entity Find(uint32_t id) const;

  void Destroy(entt::entity unit);

  /// By its id, or 0 for the standard's warden.
  uint32_t Holder(uint32_t point) const;
  void Hold(uint32_t point, uint32_t faction) { holders_[point] = faction; }
  const std::map<uint32_t, uint32_t>& holders() const { return holders_; }

  std::map<uint32_t, uint32_t> Standing() const;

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
