#ifndef NANOMMO_SERVER_NET_SERIALIZED_H_
#define NANOMMO_SERVER_NET_SERIALIZED_H_

#include <cstddef>
#include <cstdint>
#include <string>

#include "common/protocol/nanommo.pb.h"
#include "common/protocol/parts.h"
#include "common/terrain/coordinate.h"
#include "server/world/world.h"

namespace nanommo {

/// A unit's piece for a tick, serialized once and shared by the clients.
struct Serialized {
  /// A unit that has its name in it already, such as an NPC.
  Serialized(Piece::Kind kind, Position at, const std::string& bytes);
  Serialized(Piece::Kind kind, Position at, std::string bytes,
             std::string with_name);

  Piece Whole(bool with_name) const;

  Piece::Kind kind = Piece::Kind::kPlayer;
  Position at;
  std::string piece;
  std::size_t hash = 0;
  /// The piece with what rarely changes, such as its name and looks.
  std::string named;
  /// As PackGait has it.
  int32_t gait = 0;
  uint32_t after = 0;
  /// In meters, how far the skill it's using goes out from it, or 0.
  float reach = 0.0f;
};

Serialized SerializedOf(uint32_t id, const Player& player,
                        const std::string& guild);

/// After is the player it fights, and reach how far its skill goes.
Serialized SerializedOf(protocol::Monster monster, Position at, uint32_t after,
                        float reach);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_SERIALIZED_H_
