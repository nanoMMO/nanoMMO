#include "common/protocol/parts.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "common/protocol/positions.h"

namespace nanommo {

namespace {

// Room for fields besides players and monsters, term by term, 65 for sent,
// part, parts, you, experience, next level, seed, land, respawn, acked and
// steered (two-byte tags), 10 per hotbar cooldown, 2 plus 1 per known skill, 60
// for its player without the name, 25 sky, 15 crafting, 10 battle time, 14 per
// faction's kills, 8 per standard holder, 14 per score, 8 per towers count,
// 7 for game master rank and 15 for the origin.
constexpr std::size_t kRoom = 65 + 9 * 10 + 2 + 9 + 60 + 25 + 15 + 10 + 3 * 14 +
                              4 * 8 + 3 * 14 + 3 * 8 + 7 + 15;

// Names, kinds, levels, weapons and looks come once a second, and protobuf
// drops empty fields, which a name, level or kind isn't, keeping the last.
// Empty weapons and looks go with the name, as do guild and faction.
template <typename Unit>
void Update(Unit& known, const Unit& now) {
  Unit merged = now;
  if (merged.level() == 0) {
    merged.set_level(known.level());
  }
  if (merged.max_health() == 0) {
    merged.set_max_health(known.max_health());
  }
  if constexpr (std::is_same_v<Unit, protocol::Player>) {
    if (merged.name().empty()) {
      merged.set_name(known.name());
      merged.set_weapon(known.weapon());
      merged.set_guild(known.guild());
      merged.set_faction(known.faction());
      if (known.has_looks()) {
        *merged.mutable_looks() = known.looks();
      }
    }
  } else {
    if (merged.kind() == 0) {
      merged.set_kind(known.kind());
    }
  }
  known = std::move(merged);
}

// Protobuf's wire types, as a field's tag carries them.
constexpr uint32_t kVarint = 0;
constexpr uint32_t kLengthDelimited = 2;

constexpr uint32_t Tag(uint32_t field, uint32_t wire_type) {
  return field << 3 | wire_type;
}

std::size_t VarintSize(uint64_t value) {
  std::size_t size = 1;
  while (value >= 0x80) {
    value >>= 7;
    ++size;
  }
  return size;
}

void AppendVarint(std::string& bytes, uint64_t value) {
  while (value >= 0x80) {
    bytes.push_back(static_cast<char>((value & 0x7f) | 0x80));
    value >>= 7;
  }
  bytes.push_back(static_cast<char>(value));
}

// As protobuf writes a sint32, which keeps a small number small, whichever
// side of zero it's on.
uint32_t ZigZag(int32_t value) {
  return (static_cast<uint32_t>(value) << 1) ^
         static_cast<uint32_t>(value >> 31);
}

// How far the coordinate is from the origin's, held within 32 bits, which a
// unit near the client always is.
int32_t From(int32_t coordinate, int32_t origin) {
  return static_cast<int32_t>(std::clamp<int64_t>(
      int64_t{coordinate} - origin, std::numeric_limits<int32_t>::min(),
      std::numeric_limits<int32_t>::max()));
}

// The world's list a unit goes in, and its x_cm and z_cm, by field number.
struct Fields {
  uint32_t list = 0;
  uint32_t x = 0;
  uint32_t z = 0;
};

Fields FieldsOf(Piece::Kind kind) {
  switch (kind) {
    case Piece::Kind::kPlayer:
      return {.list = protocol::World::kPlayersFieldNumber,
              .x = protocol::Player::kXCmFieldNumber,
              .z = protocol::Player::kZCmFieldNumber};
    case Piece::Kind::kMonster:
      return {.list = protocol::World::kMonstersFieldNumber,
              .x = protocol::Monster::kXCmFieldNumber,
              .z = protocol::Monster::kZCmFieldNumber};
    case Piece::Kind::kNpc:
      return {.list = protocol::World::kNpcsFieldNumber,
              .x = protocol::Npc::kXCmFieldNumber,
              .z = protocol::Npc::kZCmFieldNumber};
    case Piece::Kind::kGround:
      return {.list = protocol::World::kGroundFieldNumber,
              .x = protocol::GroundItem::kXCmFieldNumber,
              .z = protocol::GroundItem::kZCmFieldNumber};
    case Piece::Kind::kWorld:
      break;
  }
  return {};
}

// The bytes of the unit's place from the origin, each coordinate with its
// tag, or none at zero.
std::size_t PlaceSize(const Fields& fields, const Piece& piece, Origin origin) {
  std::size_t size = 0;
  for (const auto& [field, value] :
       {std::pair{fields.x, ZigZag(From(piece.x_cm, origin.x_cm))},
        std::pair{fields.z, ZigZag(From(piece.z_cm, origin.z_cm))}}) {
    if (value != 0) {
      size += VarintSize(Tag(field, kVarint)) + VarintSize(value);
    }
  }
  return size;
}

// Puts the unit from the land's middle, from where it was from the world's
// origin, and draws it there.
template <typename Unit>
void FromOrigin(Unit& unit, const protocol::Position& origin) {
  unit.set_x_cm(AddCentimetres(unit.x_cm(), origin.x_cm()));
  unit.set_z_cm(AddCentimetres(unit.z_cm(), origin.z_cm()));
  unit.set_drawn_x(Metres(unit.x_cm()));
  unit.set_drawn_z(Metres(unit.z_cm()));
}

}  // namespace

std::string Unplaced(protocol::Player player) {
  player.clear_x_cm();
  player.clear_z_cm();
  return player.SerializeAsString();
}

std::string Unplaced(protocol::Monster monster) {
  monster.clear_x_cm();
  monster.clear_z_cm();
  return monster.SerializeAsString();
}

std::string Unplaced(protocol::Npc npc) {
  npc.clear_x_cm();
  npc.clear_z_cm();
  return npc.SerializeAsString();
}

std::string Unplaced(protocol::GroundItem item) {
  item.clear_x_cm();
  item.clear_z_cm();
  return item.SerializeAsString();
}

Piece Placed(const protocol::Player& player, std::string_view unplaced) {
  return {.kind = Piece::Kind::kPlayer,
          .bytes = unplaced,
          .x_cm = player.x_cm(),
          .z_cm = player.z_cm()};
}

Piece Placed(const protocol::Monster& monster, std::string_view unplaced) {
  return {.kind = Piece::Kind::kMonster,
          .bytes = unplaced,
          .x_cm = monster.x_cm(),
          .z_cm = monster.z_cm()};
}

Piece Placed(const protocol::Npc& npc, std::string_view unplaced) {
  return {.kind = Piece::Kind::kNpc,
          .bytes = unplaced,
          .x_cm = npc.x_cm(),
          .z_cm = npc.z_cm()};
}

Piece Placed(const protocol::GroundItem& item, std::string_view unplaced) {
  return {.kind = Piece::Kind::kGround,
          .bytes = unplaced,
          .x_cm = item.x_cm(),
          .z_cm = item.z_cm()};
}

std::size_t SizeOf(const Piece& piece, Origin origin) {
  if (piece.kind == Piece::Kind::kWorld) {
    return piece.bytes.size();
  }
  const Fields fields = FieldsOf(piece.kind);
  const std::size_t unit =
      PlaceSize(fields, piece, origin) + piece.bytes.size();
  return VarintSize(Tag(fields.list, kLengthDelimited)) + VarintSize(unit) +
         unit;
}

void AppendTo(std::string& world, const Piece& piece, Origin origin) {
  if (piece.kind == Piece::Kind::kWorld) {
    world.append(piece.bytes);
    return;
  }
  const Fields fields = FieldsOf(piece.kind);
  const std::size_t unit =
      PlaceSize(fields, piece, origin) + piece.bytes.size();
  AppendVarint(world, Tag(fields.list, kLengthDelimited));
  AppendVarint(world, unit);
  // The place goes in front of the rest, since protobuf takes a message's
  // fields in whatever order they come, with a coordinate of zero left out, as
  // protobuf leaves a zero out.
  const uint32_t x = ZigZag(From(piece.x_cm, origin.x_cm));
  const uint32_t z = ZigZag(From(piece.z_cm, origin.z_cm));
  if (x != 0) {
    AppendVarint(world, Tag(fields.x, kVarint));
    AppendVarint(world, x);
  }
  if (z != 0) {
    AppendVarint(world, Tag(fields.z, kVarint));
    AppendVarint(world, z);
  }
  world.append(piece.bytes);
}

std::vector<std::string> Split(const std::vector<Piece>& pieces, Origin origin,
                               int64_t sent, std::size_t max_size) {
  std::vector<std::vector<const Piece*>> groups(1);
  std::vector<std::size_t> sizes(1, 0);
  for (const Piece& piece : pieces) {
    const std::size_t size = SizeOf(piece, origin);
    if (!groups.back().empty() && sizes.back() + size + kRoom > max_size) {
      groups.emplace_back();
      sizes.push_back(0);
    }
    groups.back().push_back(&piece);
    sizes.back() += size;
  }
  std::vector<std::string> parts;
  parts.reserve(groups.size());
  for (std::size_t i = 0; i < groups.size(); ++i) {
    protocol::World header;
    header.set_sent(sent);
    header.set_part(static_cast<uint32_t>(i));
    header.set_parts(static_cast<uint32_t>(groups.size()));
    std::string part = header.SerializeAsString();
    part.reserve(part.size() + sizes[i]);
    for (const Piece* piece : groups[i]) {
      AppendTo(part, *piece, origin);
    }
    parts.push_back(std::move(part));
  }
  return parts;
}

void Parts::Add(const protocol::World& part) {
  if (part.sent() < sent_) {
    return;
  }
  if (part.sent() > sent_) {
    sent_ = part.sent();
    arrived_.clear();
    seen_.clear();
    seen_monsters_.clear();
    held_.clear();
    held_monsters_.clear();
  }
  // Each land has NPCs of its own, which may have the last one's ids.
  if (part.land() != land_) {
    npcs_.clear();
    ground_.clear();
  }
  you_ = part.you();
  experience_ = part.experience();
  next_level_ = part.next_level();
  seed_ = part.seed();
  land_ = part.land();
  respawn_ = part.respawn();
  acked_ = part.acked();
  steered_ = part.steered();
  sky_ = part.sky();
  crafting_ = part.crafting();
  battle_ = part.battle();
  game_master_ =
      part.has_game_master() ? std::optional(part.game_master()) : std::nullopt;
  cooldowns_ = {part.cooldowns().begin(), part.cooldowns().end()};
  skills_ = {part.skills().begin(), part.skills().end()};
  // Their names come once a second, in one of the parts, as the NPCs do.
  if (!part.designs().empty()) {
    designs_ = {part.designs().begin(), part.designs().end()};
  }
  arrived_.insert(part.part());
  // Each unit came from the part's origin, which we keep from the land's
  // middle, as each part can have one of its own.
  for (protocol::Player player : part.players()) {
    FromOrigin(player, part.origin());
    seen_.insert(player.id());
    Update(players_[player.id()], player);
  }
  for (protocol::Monster monster : part.monsters()) {
    FromOrigin(monster, part.origin());
    seen_monsters_.insert(monster.id());
    Update(monsters_[monster.id()], monster);
  }
  // Those that haven't changed since the world we have whole are as we have
  // them, and still here, and so are those the server held back.
  seen_.insert(part.still_players().begin(), part.still_players().end());
  seen_monsters_.insert(part.still_monsters().begin(),
                        part.still_monsters().end());
  seen_.insert(part.held_players().begin(), part.held_players().end());
  seen_monsters_.insert(part.held_monsters().begin(),
                        part.held_monsters().end());
  held_.insert(part.held_players().begin(), part.held_players().end());
  held_monsters_.insert(part.held_monsters().begin(),
                        part.held_monsters().end());
  for (protocol::Npc npc : part.npcs()) {
    FromOrigin(npc, part.origin());
    // The id first, as the right of an assignment goes before its left, and
    // a moved NPC's id is gone.
    const uint32_t id = npc.id();
    npcs_[id] = {.npc = std::move(npc), .sent = part.sent()};
  }
  std::erase_if(npcs_, [this](const auto& npc) {
    return std::chrono::microseconds(sent_ - npc.second.sent) > kNpcTimeout;
  });
  if (part.ground_size() > 0 && part.sent() != ground_sent_) {
    ground_.clear();
    ground_sent_ = part.sent();
  }
  for (protocol::GroundItem item : part.ground()) {
    FromOrigin(item, part.origin());
    ground_[item.id()] = std::move(item);
  }
  if (std::chrono::microseconds(sent_ - ground_sent_) > kNpcTimeout) {
    ground_.clear();
  }
  if (arrived_.size() == std::max(part.parts(), 1u)) {
    whole_ = sent_;
    std::erase_if(players_, [this](const auto& player) {
      return !seen_.contains(player.first);
    });
    std::erase_if(monsters_, [this](const auto& monster) {
      return !seen_monsters_.contains(monster.first);
    });
  }
}

protocol::World Parts::world() const {
  protocol::World world;
  world.set_you(you_);
  world.set_experience(experience_);
  world.set_next_level(next_level_);
  world.set_seed(seed_);
  world.set_land(land_);
  world.set_respawn(respawn_);
  world.set_acked(acked_);
  world.set_steered(steered_);
  *world.mutable_sky() = sky_;
  *world.mutable_crafting() = crafting_;
  *world.mutable_battle() = battle_;
  if (game_master_) {
    *world.mutable_game_master() = *game_master_;
  }
  world.mutable_cooldowns()->insert(cooldowns_.begin(), cooldowns_.end());
  world.mutable_skills()->Add(skills_.begin(), skills_.end());
  world.mutable_designs()->insert(designs_.begin(), designs_.end());
  world.set_sent(sent_);
  for (const auto& [id, player] : players_) {
    *world.add_players() = player;
  }
  for (const auto& [id, monster] : monsters_) {
    *world.add_monsters() = monster;
  }
  for (const auto& [id, heard] : npcs_) {
    *world.add_npcs() = heard.npc;
  }
  for (const auto& [id, item] : ground_) {
    *world.add_ground() = item;
  }
  world.mutable_held_players()->Add(held_.begin(), held_.end());
  world.mutable_held_monsters()->Add(held_monsters_.begin(),
                                     held_monsters_.end());
  return world;
}

}  // namespace nanommo
