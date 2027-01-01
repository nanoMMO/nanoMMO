#include "server/net/serialized.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "absl/hash/hash.h"

#include "server/net/shown.h"

namespace nanommo {

namespace {

// name has the rarely changing fields, already removed from unit.
template <typename Unit>
Serialized Serialize(Unit& unit, const Unit& name, Position at) {
  Serialized serialized;
  serialized.id = unit.id();
  serialized.at = at;
  serialized.gait = PackGait(unit.yaw(), unit.motion(), unit.storey(),
                             at.height.centimetres());
  Unit stance;
  stance.set_yaw(unit.yaw());
  unit.clear_yaw();
  stance.set_storey(unit.storey());
  unit.clear_storey();
  if constexpr (std::is_same_v<Unit, protocol::Player>) {
    stance.set_height_cm(at.height.centimetres());
    unit.clear_height_cm();
  }
  if (unit.motion() == protocol::MOTION_WALK ||
      unit.motion() == protocol::MOTION_RUN) {
    stance.set_motion(unit.motion());
    unit.clear_motion();
  }
  unit.clear_x_cm();
  unit.clear_z_cm();
  serialized.piece = unit.SerializeAsString();
  serialized.named = name.SerializeAsString();
  serialized.hashes = {
      .rest = static_cast<uint32_t>(absl::HashOf(serialized.piece)),
      .name = static_cast<uint32_t>(absl::HashOf(serialized.named)),
      .place = static_cast<uint32_t>(absl::HashOf(
          at.x.centimetres(), at.z.centimetres(), serialized.gait))};
  // Concatenated protobuf messages parse as one merged message.
  std::ignore = stance.AppendToString(&serialized.piece);
  serialized.named += serialized.piece;
  return serialized;
}

}  // namespace

InView::InView(std::vector<const Serialized*> sorted)
    : units(std::move(sorted)) {
  for (const Serialized* unit : units) {
    hashed.Add(unit->key(), unit->hashes);
    x.push_back(unit->at.x.centimetres());
    z.push_back(unit->at.z.centimetres());
    gait.push_back(unit->gait);
    monsters += unit->kind == Piece::Kind::kMonster ? 0 : 1;
    after.push_back(unit->after);
    reach.push_back(unit->reach > 0.0f ? unit->reach : -1.0f);
    size.push_back(static_cast<uint32_t>(kPlacedSize + unit->piece.size()));
    named_size.push_back(
        static_cast<uint32_t>(kPlacedSize + unit->named.size()));
  }
}

InView UnitsIn(const View& view, const Units& units) {
  std::vector<uint64_t> keys(view.players.begin(), view.players.end());
  for (const uint32_t id : view.monsters) {
    keys.push_back(kMonsterKeys + id);
  }
  std::ranges::sort(keys);
  std::vector<const Serialized*> in_view;
  in_view.reserve(keys.size());
  for (const uint64_t key : keys) {
    in_view.push_back(&units.at(key));
  }
  return InView(std::move(in_view));
}

Piece Serialized::Whole(bool with_name) const {
  return {.kind = kind,
          .bytes = with_name ? named : piece,
          .x_cm = at.x.centimetres(),
          .z_cm = at.z.centimetres()};
}

Serialized Serialize(protocol::Player player, Position at) {
  protocol::Player name;
  name.set_name(player.name());
  if (player.has_looks()) {
    *name.mutable_looks() = player.looks();
  }
  name.set_level(player.level());
  name.set_max_health(player.max_health());
  name.set_weapon(player.weapon());
  name.set_faction(player.faction());
  name.set_guild(player.guild());
  player.clear_name();
  player.clear_looks();
  player.clear_level();
  player.clear_max_health();
  player.clear_weapon();
  player.clear_faction();
  player.clear_guild();
  return Serialize(player, name, at);
}

Serialized Serialize(protocol::Monster monster, Position at) {
  protocol::Monster name;
  name.set_kind(monster.kind());
  name.set_level(monster.level());
  name.set_max_health(monster.max_health());
  name.set_corrupted(monster.corrupted());
  monster.clear_kind();
  monster.clear_level();
  monster.clear_max_health();
  monster.clear_corrupted();
  Serialized serialized = Serialize(monster, name, at);
  serialized.kind = Piece::Kind::kMonster;
  return serialized;
}

Serialized Serialize(uint32_t id, const Player& player,
                     const std::string& guild) {
  protocol::Player entry = ToProtocol(id, player);
  entry.set_guild(guild);
  Serialized serialized = Serialize(std::move(entry), At(player));
  serialized.after = player.target_player;
  return serialized;
}

Serialized Serialize(uint32_t id, const Monster& monster, uint32_t faction) {
  protocol::Monster entry = ToProtocol(id, monster);
  entry.set_faction(faction);
  Serialized serialized = Serialize(std::move(entry), At(monster));
  serialized.after = monster.prey;
  serialized.reach =
      monster.motion == Motion::kSkill ? monster.casting.size() : 0.0f;
  return serialized;
}

}  // namespace nanommo
