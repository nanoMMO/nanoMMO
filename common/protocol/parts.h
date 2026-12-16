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

/// A player, a monster or an NPC in a world of its own, serialized. Protobuf
/// reads worlds that follow each other as one, so pieces put one after another
/// make a world.
std::string Piece(const protocol::Player& player);
std::string Piece(const protocol::Monster& monster);
std::string Piece(const protocol::Npc& npc);
std::string Piece(const protocol::GroundItem& item);

/// The parts of a world sent at a time, each a datagram of up to max_size
/// bytes, packed from pieces.
std::vector<std::string> Split(const std::vector<std::string_view>& pieces,
                               int64_t sent,
                               std::size_t max_size = kMaxDatagramSize);

class Parts {
 public:
  void Add(const protocol::World& part);

  /// The world as we have it, all units as they last came, with those the
  /// newest world held back listed by id in held_players and held_monsters,
  /// since we have them where they were.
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
