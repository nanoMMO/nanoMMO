#include "common/protocol/parts.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <numbers>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "common/protocol/positions.h"

namespace nanommo {

namespace {

// The most bytes for fields besides players and monsters, term by term.
constexpr std::size_t kRoom = 65 + 9 * 10 + 2 + 9 + 60 + 25 + 15 + 10 + 3 * 14 +
                              4 * 8 + 3 * 14 + 3 * 8 + 7 + 15;

// Names, kinds, levels and looks come once a second, and stay until then.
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

// Protobuf's wire types.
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

// As protobuf writes a sint32.
uint32_t ZigZag(int32_t value) {
  return (static_cast<uint32_t>(value) << 1) ^
         static_cast<uint32_t>(value >> 31);
}

int32_t From(int32_t coordinate, int32_t origin) {
  return static_cast<int32_t>(std::clamp<int64_t>(
      int64_t{coordinate} - origin, std::numeric_limits<int32_t>::min(),
      std::numeric_limits<int32_t>::max()));
}

// The unit's list in the world, and its x_cm and z_cm, by field number.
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

// From the world's origin to the land's middle.
template <typename Unit>
void FromOrigin(Unit& unit, const protocol::Position& origin) {
  unit.set_x_cm(AddCentimetres(unit.x_cm(), origin.x_cm()));
  unit.set_z_cm(AddCentimetres(unit.z_cm(), origin.z_cm()));
  unit.set_drawn_x(Metres(unit.x_cm()));
  unit.set_drawn_z(Metres(unit.z_cm()));
}

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;
constexpr int32_t kYaws = 256;
// Standing, walking and running, or it's doing something else.
constexpr int32_t kGaits = 4;
constexpr int32_t kElse = 3;

template <typename Unit>
void TakeGait(Unit& unit, int32_t gait) {
  const float turn =
      static_cast<float>(gait / kGaits) / static_cast<float>(kYaws);
  unit.set_yaw((turn > 0.5f ? turn - 1.0f : turn) * kTurn);
  const bool on_foot = unit.motion() == protocol::MOTION_IDLE ||
                       unit.motion() == protocol::MOTION_WALK ||
                       unit.motion() == protocol::MOTION_RUN;
  const int32_t motion = gait % kGaits;
  if (motion != kElse) {
    unit.set_motion(static_cast<protocol::Motion>(motion));
  } else if (on_foot) {
    unit.set_motion(protocol::MOTION_IDLE);
  }
}

}  // namespace

int32_t PackGait(float yaw, protocol::Motion motion) {
  const auto step = static_cast<int32_t>(
      std::lround(std::remainder(yaw, kTurn) / kTurn * kYaws));
  const int32_t gait = motion == protocol::MOTION_IDLE ||
                               motion == protocol::MOTION_WALK ||
                               motion == protocol::MOTION_RUN
                           ? static_cast<int32_t>(motion)
                           : kElse;
  return ((step + kYaws) % kYaws) * kGaits + gait;
}

template <typename Unit, typename Ids, typename Places>
void Parts::Move(std::map<uint32_t, Unit>& units, const Ids& held,
                 const Places& places, const protocol::Position& origin,
                 std::set<uint32_t>& without) {
  for (int i = 0; i < held.size(); ++i) {
    const auto unit = units.find(held[i]);
    if (3 * i + 2 >= places.size() || places[3 * i + 2] < 0 ||
        unit == units.end()) {
      without.insert(held[i]);
      continue;
    }
    unit->second.set_x_cm(places[3 * i]);
    unit->second.set_z_cm(places[3 * i + 1]);
    FromOrigin(unit->second, origin);
    TakeGait(unit->second, places[3 * i + 2]);
  }
}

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
  // Protobuf takes fields in whatever order they come, and leaves zeros out.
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
  // Another land's NPCs may have the same ids.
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
  // They come once a second, in one of the parts.
  if (!part.designs().empty()) {
    designs_ = {part.designs().begin(), part.designs().end()};
  }
  arrived_.insert(part.part());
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
  seen_.insert(part.still_players().begin(), part.still_players().end());
  seen_monsters_.insert(part.still_monsters().begin(),
                        part.still_monsters().end());
  seen_.insert(part.held_players().begin(), part.held_players().end());
  seen_monsters_.insert(part.held_monsters().begin(),
                        part.held_monsters().end());
  Move(players_, part.held_players(), part.held_player_places(), part.origin(),
       held_);
  Move(monsters_, part.held_monsters(), part.held_monster_places(),
       part.origin(), held_monsters_);
  for (protocol::Npc npc : part.npcs()) {
    FromOrigin(npc, part.origin());
    // The id first, since the right side of an assignment goes before its left.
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
  // Those in a part that's still on its way, or lost, are as they last came.
  for (const auto& [id, player] : players_) {
    if (!seen_.contains(id)) {
      world.add_held_players(id);
    }
  }
  for (const auto& [id, monster] : monsters_) {
    if (!seen_monsters_.contains(id)) {
      world.add_held_monsters(id);
    }
  }
  return world;
}

}  // namespace nanommo
