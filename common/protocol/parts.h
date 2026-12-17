#ifndef NANOMMO_COMMON_PROTOCOL_PARTS_H_
#define NANOMMO_COMMON_PROTOCOL_PARTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Most networks carry 1500 bytes a packet, less what tunnels and VPNs
/// take, so IP never has to split a datagram this size.
constexpr std::size_t kMaxDatagramSize = 1200;

/// NPCs come once a second, so a client keeps each for this long after it last
/// heard of it, and one lost datagram doesn't make them blink out.
constexpr std::chrono::seconds kNpcTimeout{3};

/// Where the units of a world sent to a client are from, in whole
/// centimetres east and south of the land's middle. A server puts it in the
/// middle of the 32 m cell the client's player is in, which keeps the units
/// near them in two bytes each way.
struct Origin {
  int32_t x_cm = 0;
  int32_t z_cm = 0;
};

/// A piece of a world for a client. Protobuf reads worlds that follow each
/// other as one, so pieces put one after another make a world. A unit's piece
/// is serialized once for all the clients who get it, without its place,
/// which goes in front of the rest as each client's world is put together,
/// from that client's origin. Other pieces are worlds of their own.
struct Piece {
  /// A world of its own, or which of a world's lists the unit goes in.
  enum class Kind { kWorld, kPlayer, kMonster, kNpc, kGround };

  Kind kind = Kind::kWorld;
  /// A world, or the unit's message without x_cm and z_cm.
  std::string_view bytes;
  /// For a unit, where it is, in whole centimetres east and south of the
  /// land's middle.
  int32_t x_cm = 0;
  int32_t z_cm = 0;
};

/// A unit's message without its place, serialized, which a Piece puts its
/// place in front of.
std::string Unplaced(protocol::Player player);
std::string Unplaced(protocol::Monster monster);
std::string Unplaced(protocol::Npc npc);
std::string Unplaced(protocol::GroundItem item);

/// The unit's piece, from its message, which has its place from the land's
/// middle, and its bytes from Unplaced, which have to outlive the piece.
Piece Placed(const protocol::Player& player, std::string_view unplaced);
Piece Placed(const protocol::Monster& monster, std::string_view unplaced);
Piece Placed(const protocol::Npc& npc, std::string_view unplaced);
Piece Placed(const protocol::GroundItem& item, std::string_view unplaced);

/// How many bytes the piece takes in a world from the origin, and those bytes
/// put on the end of a world.
std::size_t SizeOf(const Piece& piece, Origin origin);
void AppendTo(std::string& world, const Piece& piece, Origin origin);

/// The parts of a world sent at a time, each a datagram of up to max_size
/// bytes, packed from pieces, with the units from the origin.
std::vector<std::string> Split(const std::vector<Piece>& pieces, Origin origin,
                               int64_t sent,
                               std::size_t max_size = kMaxDatagramSize);

class Parts {
 public:
  /// A part as it came, whose units are from its origin, which Parts keeps
  /// from the land's middle, as it draws them there too.
  void Add(const protocol::World& part);

  /// The world as we have it, all units as they last came, from the land's
  /// middle without an origin, and drawn where they are, with those the newest
  /// world held back listed by id in held_players and held_monsters, since we
  /// have them where they were.
  protocol::World world() const;

  /// The monsters world() has, by their ids, without copying them, or the
  /// rest of the world.
  const std::map<uint32_t, protocol::Monster>& monsters() const {
    return monsters_;
  }

  /// The newest world that's come whole, every part of it, by when it was
  /// sent, or 0: the server leaves out of the next ones what hasn't changed
  /// since.
  int64_t whole() const { return whole_; }

 private:
  struct HeardNpc {
    protocol::Npc npc;
    /// When the world it last came in was sent.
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
  // To a game master alone.
  std::optional<protocol::GameMaster> game_master_;
  std::map<uint32_t, uint32_t> cooldowns_;
  std::vector<uint32_t> skills_;
  std::map<uint32_t, std::string> designs_;
  int64_t sent_ = 0;
  int64_t whole_ = 0;
  std::map<uint32_t, protocol::Player> players_;
  std::map<uint32_t, protocol::Monster> monsters_;
  std::map<uint32_t, HeardNpc> npcs_;
  std::map<uint32_t, protocol::GroundItem> ground_;
  int64_t ground_sent_ = 0;
  std::set<uint32_t> arrived_;
  std::set<uint32_t> seen_;
  std::set<uint32_t> seen_monsters_;
  std::set<uint32_t> held_;
  std::set<uint32_t> held_monsters_;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_PARTS_H_
