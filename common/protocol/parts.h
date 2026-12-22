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

/// Under the usual 1500 bytes less a tunnel's share, which IP won't split.
constexpr std::size_t kMaxDatagramSize = 1200;

/// NPCs come once a second, and this rides out a lost datagram.
constexpr std::chrono::seconds kNpcTimeout{3};

/// In centimeters from the land's middle, near the player for smaller numbers.
struct Origin {
  int32_t x_cm = 0;
  int32_t z_cm = 0;
};

/// A unit is serialized once for all clients, with its place put in per client.
struct Piece {
  enum class Kind { kWorld, kPlayer, kMonster, kNpc, kGround };

  Kind kind = Kind::kWorld;
  /// Of a world, or of a unit without x_cm and z_cm.
  std::string_view bytes;
  /// In centimeters from the land's middle.
  int32_t x_cm = 0;
  int32_t z_cm = 0;
};

/// The unit's bytes without its place.
std::string Unplaced(protocol::Player player);
std::string Unplaced(protocol::Monster monster);
std::string Unplaced(protocol::Npc npc);
std::string Unplaced(protocol::GroundItem item);

/// `unplaced` has to outlive the piece.
Piece Placed(const protocol::Player& player, std::string_view unplaced);
Piece Placed(const protocol::Monster& monster, std::string_view unplaced);
Piece Placed(const protocol::Npc& npc, std::string_view unplaced);
Piece Placed(const protocol::GroundItem& item, std::string_view unplaced);

std::size_t SizeOf(const Piece& piece, Origin origin);
void AppendTo(std::string& world, const Piece& piece, Origin origin);

/// The yaw to 1.4 degrees, whether it stands, walks or runs, and its storey,
/// which a client from before storeys takes for whole turns.
int32_t PackGait(float yaw, protocol::Motion motion, int storey = 0);

/// A packed field's numbers in protobuf's bytes, quicker than through a
/// message.
class Packed {
 public:
  explicit Packed(uint32_t field) : field_(field) {}

  void Add(uint32_t number);
  /// Four at a time, as a moved unit takes.
  void AddSigned(const std::array<int32_t, 4>& numbers);
  /// The field on its own, which leaves this one empty.
  std::string Take();

 private:
  uint32_t field_;
  std::string numbers_;
};

/// Adds where a player or monster is to the moved ones, without the rest of it.
/// `before` is the id before it in a list whose ids go up, or 0 for the first.
void AddMoved(Packed& moved, uint32_t before, uint32_t id, Origin at,
              int32_t gait, Origin origin);

/// Datagrams of up to max_size bytes, with room in each for `own` more.
std::vector<std::string> Split(const std::vector<Piece>& pieces, Origin origin,
                               int64_t sent, std::size_t own = 0,
                               std::size_t max_size = kMaxDatagramSize);

class Parts {
 public:
  void Add(const protocol::World& part);

  /// Units are from the land's middle here, with held ones as they last came,
  /// among them those of a part that's lost or still on its way.
  protocol::World world() const;

  /// Without copying the world.
  const std::map<uint32_t, protocol::Monster>& monsters() const {
    return monsters_;
  }

  const std::map<uint32_t, protocol::Player>& players() const {
    return players_;
  }

  /// When the newest world with all its parts here was sent, or 0.
  int64_t whole() const { return wholes_.empty() ? 0 : wholes_.front(); }

  /// Tells the server which of its last worlds came with all their parts.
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
  uint32_t respawn_ = 0;
  uint32_t acked_ = 0;
  bool steered_ = false;
  protocol::Sky sky_;
  protocol::Crafting crafting_;
  protocol::Battle battle_;
  std::optional<protocol::GameMaster> game_master_;
  std::map<uint32_t, uint32_t> cooldowns_;
  std::vector<uint32_t> skills_;
  std::map<uint32_t, std::string> designs_;
  int64_t sent_ = 0;
  /// The newest first.
  std::deque<int64_t> wholes_;
  std::map<uint32_t, protocol::Player> players_;
  std::map<uint32_t, protocol::Monster> monsters_;
  std::map<uint32_t, HeardNpc> npcs_;
  std::map<uint32_t, protocol::GroundItem> ground_;
  int64_t ground_sent_ = 0;
  std::set<uint32_t> arrived_;
  /// Whether the newest world has changes alone.
  bool changes_ = false;
  std::set<uint32_t> seen_;
  std::set<uint32_t> seen_monsters_;
  std::set<uint32_t> held_;
  std::set<uint32_t> held_monsters_;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_PARTS_H_
