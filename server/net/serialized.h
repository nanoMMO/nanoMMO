#ifndef NANOMMO_SERVER_NET_SERIALIZED_H_
#define NANOMMO_SERVER_NET_SERIALIZED_H_

#include <cstdint>
#include <string>
#include <vector>

#include "absl/container/flat_hash_map.h"

#include "common/protocol/nanommo.pb.h"
#include "common/protocol/parts.h"
#include "common/terrain/coordinate.h"
#include "server/net/interest.h"
#include "server/net/remembered.h"
#include "server/world/world.h"

namespace nanommo {

/// Monsters' and players' ids count apart, and monsters' keys come after.
constexpr uint64_t kMonsterKeys = uint64_t{1} << 32;

/// A player or monster for a tick, serialized once and shared by the clients.
struct Serialized {
  Piece Whole(bool with_name) const;

  uint64_t key() const {
    return kind == Piece::Kind::kMonster ? kMonsterKeys + id : id;
  }

  Piece::Kind kind = Piece::Kind::kPlayer;
  uint32_t id = 0;
  Position at;
  /// As PackGait has it.
  int32_t gait = 0;
  Hashes hashes;
  std::string piece;
  /// The piece with what rarely changes, such as its name and looks.
  std::string named;
  /// The player it fights.
  uint32_t after = 0;
  /// In meters, how far the skill it's using goes out from it, or 0.
  float reach = 0.0f;
};

/// By their keys.
using Units = absl::flat_hash_map<uint64_t, Serialized>;

/// The view's players and monsters, in order of their keys.
std::vector<const Serialized*> UnitsIn(const View& view, const Units& units);

Serialized Serialize(protocol::Player player, Position at);
Serialized Serialize(protocol::Monster monster, Position at);

Serialized Serialize(uint32_t id, const Player& player,
                     const std::string& guild);
Serialized Serialize(uint32_t id, const Monster& monster, uint32_t faction = 0);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_SERIALIZED_H_
