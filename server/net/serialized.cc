#include "server/net/serialized.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "absl/hash/hash.h"

#include "server/net/shown.h"

namespace nanommo {

Serialized::Serialized(Piece::Kind kind, Position at, const std::string& bytes)
    : Serialized(kind, at, bytes, bytes) {}

Serialized::Serialized(Piece::Kind kind, Position at, std::string bytes,
                       std::string with_name)
    : kind(kind),
      at(at),
      piece(std::move(bytes)),
      hash(absl::HashOf(std::string_view(piece), at.x.centimetres(),
                        at.z.centimetres())),
      named(std::move(with_name)) {}

Piece Serialized::Whole(bool with_name) const {
  return {.kind = kind,
          .bytes = with_name ? named : piece,
          .x_cm = at.x.centimetres(),
          .z_cm = at.z.centimetres()};
}

Serialized SerializedOf(uint32_t id, const Player& player,
                        const std::string& guild) {
  protocol::Player entry = ToProtocol(id, player);
  entry.set_guild(guild);
  std::string named = Unplaced(entry);
  entry.clear_name();
  entry.clear_looks();
  entry.clear_level();
  entry.clear_max_health();
  entry.clear_weapon();
  entry.clear_faction();
  entry.clear_guild();
  const int32_t gait = PackGait(entry.yaw(), entry.motion());
  Serialized serialized(Piece::Kind::kPlayer, {.x = player.x, .z = player.z},
                        Unplaced(std::move(entry)), std::move(named));
  serialized.gait = gait;
  serialized.after = player.target_player;
  return serialized;
}

Serialized SerializedOf(protocol::Monster monster, Position at, uint32_t after,
                        float reach) {
  std::string named = Unplaced(monster);
  monster.clear_kind();
  monster.clear_level();
  monster.clear_max_health();
  const int32_t gait = PackGait(monster.yaw(), monster.motion());
  Serialized serialized(Piece::Kind::kMonster, at,
                        Unplaced(std::move(monster)), std::move(named));
  serialized.gait = gait;
  serialized.after = after;
  serialized.reach = reach;
  return serialized;
}

}  // namespace nanommo
