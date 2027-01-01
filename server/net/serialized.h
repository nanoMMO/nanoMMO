#ifndef NANOMMO_SERVER_NET_SERIALIZED_H_
#define NANOMMO_SERVER_NET_SERIALIZED_H_

#include <cstddef>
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

/// Player and monster ids overlap, so monster keys start here.
constexpr uint64_t kMonsterKeys = uint64_t{1} << 32;

/// A player or monster, serialized once per tick and shared by all clients.
struct Serialized {
  Piece Whole(bool with_name) const;

  uint64_t key() const {
    return kind == Piece::Kind::kMonster ? kMonsterKeys + id : id;
  }

  Piece::Kind kind = Piece::Kind::kPlayer;
  uint32_t id = 0;
  Position at;
  /// From PackGait().
  int32_t gait = 0;
  Hashes hashes;
  std::string piece;
  /// piece with the rarely changing fields added.
  std::string named;
  /// Id of the player it targets.
  uint32_t after = 0;
  /// Meters. Reach of the skill in use, or 0.
  float reach = 0.0f;
};

using Units = absl::flat_hash_map<uint64_t, Serialized>;

/// Approximate bytes of the tag, the size and the position of a whole unit.
constexpr std::size_t kPlacedSize = 8;

/// The units that the players of a cell see, in ascending order of the keys.
/// Choose() goes through them for each of the players, and what it compares is
/// in arrays for that reason.
struct InView {
  InView() = default;
  explicit InView(std::vector<const Serialized*> sorted);

  std::vector<const Serialized*> units;
  /// Index of the first monster. The players come before.
  std::size_t monsters = 0;
  HashedUnits hashed;
  /// Centimeters.
  std::vector<int32_t> x;
  std::vector<int32_t> z;
  /// Serialized::gait.
  std::vector<int32_t> gait;
  /// Serialized::after.
  std::vector<uint32_t> after;
  /// Meters. Reach of the skill in use, or below 0.
  std::vector<float> reach;
  /// Approximate bytes of a whole piece in a datagram, without and with the
  /// name.
  std::vector<uint32_t> size;
  std::vector<uint32_t> named_size;
};

InView UnitsIn(const View& view, const Units& units);

Serialized Serialize(protocol::Player player, Position at);
Serialized Serialize(protocol::Monster monster, Position at);

Serialized Serialize(uint32_t id, const Player& player,
                     const std::string& guild);
Serialized Serialize(uint32_t id, const Monster& monster, uint32_t faction = 0);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_SERIALIZED_H_
