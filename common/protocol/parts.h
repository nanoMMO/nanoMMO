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

/// The yaw to 1.4 degrees, and whether it stands, walks or runs.
int32_t PackGait(float yaw, protocol::Motion motion);

/// Datagrams of up to max_size bytes.
std::vector<std::string> Split(const std::vector<Piece>& pieces, Origin origin,
                               int64_t sent,
                               std::size_t max_size = kMaxDatagramSize);

class Parts {
 public:
  void Add(const protocol::World& part);

  /// Units are from the land's middle here, with held ones as they last came.
  protocol::World world() const;

  /// Without copying the world.
  const std::map<uint32_t, protocol::Monster>& monsters() const {
    return monsters_;
  }

  /// When the newest world with all its parts here was sent, or 0.
  int64_t whole() const { return whole_; }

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
  int64_t whole_ = 0;
  std::map<uint32_t, protocol::Player> players_;
  std::map<uint32_t, protocol::Monster> monsters_;
  std::map<uint32_t, HeardNpc> npcs_;
  std::map<uint32_t, protocol::GroundItem> ground_;
  int64_t ground_sent_ = 0;
  std::set<uint32_t> arrived_;
  /// For the first of the held, places three numbers each.
  template <typename Unit, typename Ids, typename Places>
  static void Move(std::map<uint32_t, Unit>& units, const Ids& held,
                   const Places& places, const protocol::Position& origin,
                   std::set<uint32_t>& without);

  std::set<uint32_t> seen_;
  std::set<uint32_t> seen_monsters_;
  std::set<uint32_t> held_;
  std::set<uint32_t> held_monsters_;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_PARTS_H_
