#include "common/protocol/parts.h"

#include <algorithm>
#include <array>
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

// Maximum encoded size of sent, part and parts.
constexpr std::size_t kHeader = 10 + 3 + 3;

// Snapshots acked per input. Covers a frame of 200 ms.
constexpr std::size_t kMostTold = 4;

// Values per unit in moved_players and moved_monsters.
constexpr int kMovedNumbers = 4;

// Keeps the known values of fields that the server omits while unchanged.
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

// Protobuf wire types.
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

// Maximum varint sizes for 32 and 64 bits.
constexpr std::size_t kMostVarint32 = 5;
constexpr std::size_t kMostVarint = 10;

char* PutVarint(char* to, uint64_t value) {
  while (value >= 0x80) {
    *to++ = static_cast<char>((value & 0x7f) | 0x80);
    value >>= 7;
  }
  *to++ = static_cast<char>(value);
  return to;
}

void AppendVarint(std::string& bytes, uint64_t value) {
  std::array<char, kMostVarint> varint;
  bytes.append(varint.data(), PutVarint(varint.data(), value));
}

// Room for the tag and the length of a packed field.
constexpr std::size_t kMostHeader = 2 * kMostVarint32;

// Puts the tag and the length of a packed field in front of the numbers, which
// take `size` bytes from kMostHeader on.
std::string PackedField(uint32_t field, std::string bytes, std::size_t size) {
  std::array<char, kMostHeader> header;
  char* const numbers =
      PutVarint(PutVarint(header.data(), Tag(field, kLengthDelimited)), size);
  const std::size_t gap = kMostHeader - (numbers - header.data());
  std::copy(header.data(), numbers, bytes.data() + gap);
  bytes.resize(kMostHeader + size);
  bytes.erase(0, gap);
  return bytes;
}

// Protobuf's sint32 encoding.
uint32_t ZigZag(int32_t value) {
  return (static_cast<uint32_t>(value) << 1) ^
         static_cast<uint32_t>(value >> 31);
}

int32_t UnZigZag(uint32_t value) {
  return static_cast<int32_t>(value >> 1) ^ -static_cast<int32_t>(value & 1);
}

int32_t From(int32_t coordinate, int32_t origin) {
  return static_cast<int32_t>(std::clamp<int64_t>(
      int64_t{coordinate} - origin, std::numeric_limits<int32_t>::min(),
      std::numeric_limits<int32_t>::max()));
}

// Field numbers of the unit list in World, and of x_cm and z_cm in the unit.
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

// Rebases positions from World.origin to the center of the land or the world.
template <typename Unit>
void FromOrigin(Unit& unit, const protocol::Position& origin) {
  unit.set_x_cm(AddCentimetres(unit.x_cm(), origin.x_cm()));
  unit.set_z_cm(AddCentimetres(unit.z_cm(), origin.z_cm()));
  unit.set_drawn_x(Metres(unit.x_cm()));
  unit.set_drawn_z(Metres(unit.z_cm()));
  if constexpr (std::is_same_v<Unit, protocol::Player>) {
    unit.set_drawn_height(Metres(unit.height_cm()));
  }
}

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;
constexpr int32_t kYaws = 256;
// Values of motion in the gait. kElse is a motion other than these three.
constexpr int32_t kGaits = 4;
constexpr int32_t kElse = 3;
// Zigzag storeys are below kHeights, where the heights over storey 0 start. The
// ones over another storey start at kAbove, with the storey in the low bits.
constexpr uint32_t kHeights = 32;
constexpr uint32_t kAbove = kHeights + (1u << 18);
constexpr int32_t kMostHeight = 130'000;
constexpr int32_t kMostAbove = 25'000;

struct Height {
  int32_t storey = 0;
  int32_t centimetres = 0;
};

uint32_t LevelOf(Height height) {
  if (height.centimetres == 0) {
    return ZigZag(height.storey);
  }
  if (height.storey == 0) {
    return kHeights +
           ZigZag(std::clamp(height.centimetres, -kMostHeight, kMostHeight));
  }
  return kAbove +
         ZigZag(std::clamp(height.centimetres, -kMostAbove, kMostAbove)) *
             kHeights +
         ZigZag(height.storey);
}

Height HeightOf(uint32_t level) {
  if (level < kHeights) {
    return {.storey = UnZigZag(level)};
  }
  if (level < kAbove) {
    return {.centimetres = UnZigZag(level - kHeights)};
  }
  return {.storey = UnZigZag((level - kAbove) % kHeights),
          .centimetres = UnZigZag((level - kAbove) / kHeights)};
}

template <typename Unit>
void TakeGait(Unit& unit, int32_t gait) {
  const float turn =
      static_cast<float>(gait / kGaits % kYaws) / static_cast<float>(kYaws);
  unit.set_yaw((turn > 0.5f ? turn - 1.0f : turn) * kTurn);
  const bool on_foot = unit.motion() == protocol::MOTION_IDLE ||
                       unit.motion() == protocol::MOTION_WALK ||
                       unit.motion() == protocol::MOTION_RUN;
  const Height height = HeightOf(static_cast<uint32_t>(gait / kGaits / kYaws));
  unit.set_storey(height.storey);
  if constexpr (std::is_same_v<Unit, protocol::Player>) {
    unit.set_height_cm(height.centimetres);
    unit.set_drawn_height(Metres(unit.height_cm()));
  }
  const int32_t motion = gait % kGaits;
  if (motion != kElse) {
    unit.set_motion(static_cast<protocol::Motion>(motion));
  } else if (on_foot) {
    unit.set_motion(protocol::MOTION_IDLE);
  }
}

// Applies packed positions. Skips units the client doesn't have in full.
template <typename Unit, typename Numbers>
void Move(std::map<uint32_t, Unit>& units, const Numbers& moved,
          const protocol::Position& origin, std::set<uint32_t>& seen) {
  uint32_t id = 0;
  for (int i = 0; i + kMovedNumbers <= moved.size(); i += kMovedNumbers) {
    // A negative id starts a new list. Protobuf concatenates repeated fields.
    id = moved[i] > 0 ? id + static_cast<uint32_t>(moved[i])
                      : static_cast<uint32_t>(-int64_t{moved[i]});
    const auto unit = units.find(id);
    if (unit == units.end() || moved[i + 3] < 0) {
      continue;
    }
    seen.insert(id);
    unit->second.set_x_cm(moved[i + 1]);
    unit->second.set_z_cm(moved[i + 2]);
    FromOrigin(unit->second, origin);
    TakeGait(unit->second, moved[i + 3]);
  }
}

}  // namespace

int32_t PackGait(float yaw, protocol::Motion motion, int storey,
                 int32_t height_cm) {
  const auto step = static_cast<int32_t>(
      std::lround(std::remainder(yaw, kTurn) / kTurn * kYaws));
  const int32_t gait = motion == protocol::MOTION_IDLE ||
                               motion == protocol::MOTION_WALK ||
                               motion == protocol::MOTION_RUN
                           ? static_cast<int32_t>(motion)
                           : kElse;
  const uint32_t level = LevelOf({.storey = storey, .centimetres = height_cm});
  return (static_cast<int32_t>(level) * kYaws + (step + kYaws) % kYaws) *
             kGaits +
         gait;
}

std::string PackIds(uint32_t field, std::span<const uint32_t> ids) {
  std::string bytes(kMostHeader + ids.size() * kMostVarint32, '\0');
  char* const numbers = bytes.data() + kMostHeader;
  char* end = numbers;
  for (const uint32_t id : ids) {
    end = PutVarint(end, id);
  }
  const std::size_t size = end - numbers;
  return PackedField(field, std::move(bytes), size);
}

std::string PackMoved(uint32_t field, std::span<const MovedUnit> units,
                      Origin origin) {
  std::string bytes(kMostHeader + units.size() * 4 * kMostVarint32, '\0');
  char* const numbers = bytes.data() + kMostHeader;
  char* end = numbers;
  uint32_t before = 0;
  for (const MovedUnit& unit : units) {
    end = PutVarint(
        end, ZigZag(before == 0 ? -static_cast<int32_t>(unit.id)
                                : static_cast<int32_t>(unit.id - before)));
    end = PutVarint(end, ZigZag(From(unit.x_cm, origin.x_cm)));
    end = PutVarint(end, ZigZag(From(unit.z_cm, origin.z_cm)));
    end = PutVarint(end, ZigZag(unit.gait));
    before = unit.id;
  }
  const std::size_t size = end - numbers;
  return PackedField(field, std::move(bytes), size);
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
  // Protobuf accepts fields in arbitrary order and omits zeros.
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
                               int64_t sent, std::size_t own,
                               std::size_t max_size) {
  std::vector<std::vector<const Piece*>> groups(1);
  std::vector<std::size_t> sizes(1, 0);
  for (const Piece& piece : pieces) {
    const std::size_t size = SizeOf(piece, origin);
    if (!groups.back().empty() &&
        sizes.back() + size + kHeader + own > max_size) {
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
  // Ids are unique per land, and in a joined world.
  if (part.land() != land_ && !(part.joined() && joined_)) {
    npcs_.clear();
    blights_.clear();
  }
  you_ = part.you();
  experience_ = part.experience();
  next_level_ = part.next_level();
  seed_ = part.seed();
  land_ = part.land();
  joined_ = part.joined();
  respawn_ = part.respawn();
  acked_ = part.acked();
  steered_ = part.steered();
  seat_ = part.seat();
  air_ = part.has_air() ? std::optional(part.air()) : std::nullopt;
  jumps_ = part.jumps();
  tired_ = part.tired();
  dash_ = part.has_dash() ? std::optional(part.dash()) : std::nullopt;
  changes_ = part.changes();
  sky_ = part.sky();
  crafting_ = part.crafting();
  harvesting_ = part.harvesting();
  battle_ = part.battle();
  dungeon_ = part.dungeon();
  game_master_ =
      part.has_game_master() ? std::optional(part.game_master()) : std::nullopt;
  cooldowns_ = {part.cooldowns().begin(), part.cooldowns().end()};
  skills_ = {part.skills().begin(), part.skills().end()};
  // Sent once a second, in one of the parts.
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
  held_.insert(part.held_players().begin(), part.held_players().end());
  held_monsters_.insert(part.held_monsters().begin(),
                        part.held_monsters().end());
  Move(players_, part.moved_players(), part.origin(), seen_);
  Move(monsters_, part.moved_monsters(), part.origin(), seen_monsters_);
  for (const uint32_t id : part.gone_players()) {
    players_.erase(id);
  }
  for (const uint32_t id : part.gone_monsters()) {
    monsters_.erase(id);
  }
  for (protocol::Npc npc : part.npcs()) {
    FromOrigin(npc, part.origin());
    // Read the id before the move, since the right side is evaluated first.
    const uint32_t id = npc.id();
    npcs_[id] = {.npc = std::move(npc), .sent = part.sent()};
  }
  std::erase_if(npcs_, [this](const auto& npc) {
    return std::chrono::microseconds(sent_ - npc.second.sent) > kNpcTimeout;
  });
  // All of them come in one part.
  if (part.blights_size() > 0) {
    blights_ = {part.blights().begin(), part.blights().end()};
    blights_sent_ = part.sent();
  } else if (std::chrono::microseconds(sent_ - blights_sent_) > kNpcTimeout) {
    blights_.clear();
  }
  if (arrived_.size() == std::max(part.parts(), 1u)) {
    if (whole() != sent_) {
      wholes_.push_front(sent_);
      wholes_.resize(std::min(wholes_.size(), kMostTold));
    }
    if (!changes_) {
      std::erase_if(players_, [this](const auto& player) {
        return !seen_.contains(player.first);
      });
      std::erase_if(monsters_, [this](const auto& monster) {
        return !seen_monsters_.contains(monster.first);
      });
    }
  }
}

void Parts::TellSeen(protocol::Input& input) const {
  input.set_seen(whole());
  input.clear_seen_before();
  for (std::size_t i = 1; i < wholes_.size(); ++i) {
    const int64_t before = wholes_.front() - wholes_[i];
    if (before > std::numeric_limits<uint32_t>::max()) {
      break;
    }
    input.add_seen_before(static_cast<uint32_t>(before));
  }
}

protocol::World Parts::world() const {
  protocol::World world;
  world.set_you(you_);
  world.set_experience(experience_);
  world.set_next_level(next_level_);
  world.set_seed(seed_);
  world.set_land(land_);
  world.set_joined(joined_);
  world.set_respawn(respawn_);
  world.set_acked(acked_);
  world.set_steered(steered_);
  world.set_seat(seat_);
  if (air_) {
    *world.mutable_air() = *air_;
  }
  world.set_jumps(jumps_);
  world.set_tired(tired_);
  if (dash_) {
    *world.mutable_dash() = *dash_;
  }
  *world.mutable_sky() = sky_;
  *world.mutable_crafting() = crafting_;
  *world.mutable_harvesting() = harvesting_;
  *world.mutable_battle() = battle_;
  *world.mutable_dungeon() = dungeon_;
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
  world.mutable_blights()->Add(blights_.begin(), blights_.end());
  world.mutable_held_players()->Add(held_.begin(), held_.end());
  world.mutable_held_monsters()->Add(held_monsters_.begin(),
                                     held_monsters_.end());
  if (whole() == sent_) {
    return world;
  }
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
