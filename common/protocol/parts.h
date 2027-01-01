#ifndef NANOMMO_COMMON_PROTOCOL_PARTS_H_
#define NANOMMO_COMMON_PROTOCOL_PARTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Fits a 1500 byte MTU with tunnel overhead, which avoids IP fragmentation.
constexpr std::size_t kMaxDatagramSize = 1200;

/// NPCs are sent once a second. Tolerates two lost datagrams.
constexpr std::chrono::seconds kNpcTimeout{3};

/// Base of the positions in a snapshot, in centimeters from the center of the
/// land or of a joined world. Near the player, which keeps the varints at two
/// bytes.
struct Origin {
  int32_t x_cm = 0;
  int32_t z_cm = 0;
};

/// A unit is serialized once per tick for all clients. AppendTo() adds the
/// position relative to each client's origin.
struct Piece {
  enum class Kind { kWorld, kPlayer, kMonster, kNpc, kGround };

  Kind kind = Kind::kWorld;
  /// Encoded World fields, or a unit without x_cm and z_cm.
  std::string_view bytes;
  /// Centimeters from the same center as Origin.
  int32_t x_cm = 0;
  int32_t z_cm = 0;
};

/// Encodes the unit without its position.
std::string Unplaced(protocol::Player player);
std::string Unplaced(protocol::Monster monster);
std::string Unplaced(protocol::Npc npc);
std::string Unplaced(protocol::GroundItem item);

/// `unplaced` must outlive the piece.
Piece Placed(const protocol::Player& player, std::string_view unplaced);
Piece Placed(const protocol::Monster& monster, std::string_view unplaced);
Piece Placed(const protocol::Npc& npc, std::string_view unplaced);
Piece Placed(const protocol::GroundItem& item, std::string_view unplaced);

std::size_t SizeOf(const Piece& piece, Origin origin);
void AppendTo(std::string& world, const Piece& piece, Origin origin);

/// Packs the pose of a moving unit. Clients older than storeys read the storey
/// as whole turns of the yaw.
///
/// ```
///   bit 10 and up        9 to 2             1 to 0
///   +-------------------+------------------+-------------------------+
///   | storey, zigzag,   | yaw, 256 steps   | 0 idle, 1 walk, 2 run,  |
///   | or 32 + height,   | of 1.4 degrees   | 3 other                 |
///   | zigzag cm         |                  |                         |
///   +-------------------+------------------+-------------------------+
///     2 bytes, 3 for a height within 5 m, and 4 for one over a storey
/// ```
int32_t PackGait(float yaw, protocol::Motion motion, int storey = 0,
                 int32_t height_cm = 0);

/// Encodes a packed repeated field without building a message, for speed.
class Packed {
 public:
  explicit Packed(uint32_t field) : field_(field) {}

  void Add(uint32_t number);
  /// The four values of a moved unit.
  void AddSigned(const std::array<int32_t, 4>& numbers);
  /// Returns the field with its tag and length, and clears the values.
  std::string Take();

 private:
  uint32_t field_;
  std::string numbers_;
};

/// Appends a unit whose position alone changed to moved_players or
/// moved_monsters. `before` is the previous id in ascending order, or 0 for the
/// first, which is sent negated to mark the start of a list.
///
/// ```
///   sint32 varints, about 7 bytes a unit
///   +-------------------+----------------+----------------+------------+
///   | -id, id - before  | x_cm - origin  | z_cm - origin  | PackGait() |
///   +-------------------+----------------+----------------+------------+
/// ```
void AddMoved(Packed& moved, uint32_t before, uint32_t id, Origin at,
              int32_t gait, Origin origin);

/// Packs the pieces into datagrams of up to max_size bytes with `own` bytes to
/// spare for the player's fields, which the server appends to each. A
/// datagram has no length prefix and parses as one World.
///
/// ```
///   sent  part  parts | pieces                                | player part
///   +-----+-----+-----+--------------------+------------------+------------+
///   |     |     |     | id lists, moved_*  | units, NPCs, ... | you, acked |
///   +-----+-----+-----+--------------------+------------------+------------+
///
///   unit = tag | size | x_cm | z_cm | bytes from Unplaced()
/// ```
std::vector<std::string> Split(const std::vector<Piece>& pieces, Origin origin,
                               int64_t sent, std::size_t own = 0,
                               std::size_t max_size = kMaxDatagramSize);

/// Client side of the snapshots. Merges parts and deltas into the latest world.
class Parts {
 public:
  void Add(const protocol::World& part);

  /// Positions are relative to the center of the land or the joined world.
  /// held_players and held_monsters include units from parts that haven't
  /// arrived.
  protocol::World world() const;

  /// Without a copy.
  const std::map<uint32_t, protocol::Monster>& monsters() const {
    return monsters_;
  }

  const std::map<uint32_t, protocol::Player>& players() const {
    return players_;
  }

  const std::vector<protocol::Blight>& blights() const { return blights_; }

  const protocol::Battle& battle() const { return battle_; }

  /// Milliseconds by skill, as in World.cooldowns.
  const std::map<uint32_t, uint32_t>& cooldowns() const { return cooldowns_; }

  /// That of the player, or nullopt on foot.
  const std::optional<protocol::Air>& air() const { return air_; }

  /// World.sent of the newest snapshot received in full, or 0.
  int64_t whole() const { return wholes_.empty() ? 0 : wholes_.front(); }

  /// Sets the acks, Input.seen and Input.seen_before.
  void TellSeen(protocol::Input& input) const;

 private:
  struct HeardNpc {
    protocol::Npc npc;
    int64_t sent = 0;
  };

  uint32_t you_ = 0;
  uint32_t experience_ = 0;
  uint32_t next_level_ = 0;
  uint32_t seed_ = 0;
  uint32_t land_ = 0;
  bool joined_ = false;
  uint32_t respawn_ = 0;
  uint32_t acked_ = 0;
  bool steered_ = false;
  uint32_t seat_ = 0;
  std::optional<protocol::Air> air_;
  uint32_t jumps_ = 0;
  float tired_ = 0.0f;
  std::optional<protocol::Dash> dash_;
  protocol::Sky sky_;
  protocol::Crafting crafting_;
  protocol::Harvesting harvesting_;
  protocol::Battle battle_;
  protocol::Dungeon dungeon_;
  std::optional<protocol::GameMaster> game_master_;
  std::map<uint32_t, uint32_t> cooldowns_;
  std::vector<uint32_t> skills_;
  std::map<uint32_t, std::string> designs_;
  int64_t sent_ = 0;
  /// World.sent of the snapshots received in full, newest first.
  std::deque<int64_t> wholes_;
  std::map<uint32_t, protocol::Player> players_;
  std::map<uint32_t, protocol::Monster> monsters_;
  std::map<uint32_t, HeardNpc> npcs_;
  std::vector<protocol::Blight> blights_;
  int64_t blights_sent_ = 0;
  std::set<uint32_t> arrived_;
  /// World.changes of the newest snapshot.
  bool changes_ = false;
  std::set<uint32_t> seen_;
  std::set<uint32_t> seen_monsters_;
  std::set<uint32_t> held_;
  std::set<uint32_t> held_monsters_;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_PARTS_H_
