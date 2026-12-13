#include "common/protocol/parts.h"

#include <algorithm>
#include <chrono>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace nanommo {

namespace {

// Room for the fields besides the players and the monsters: sent, part,
// parts, and the client's own you, experience, next level, seed, land,
// respawn, acked and steered, whose field numbers take two bytes, its
// cooldowns, up to ten bytes each for the nine skills a hotbar holds, the
// skills it knows, a byte each, after two for the field, its own player,
// without its name, up to 60 bytes, the sky, up to 25, what it's making, up
// to 15, and Campus Martius's time left, up to 10, its three factions'
// kills, up to 14 each, who holds each of its four standards, up to 8, and
// the three factions' scores, up to 14, towers standing, up to 8, and for a
// game master, what they are, up to 7.
constexpr std::size_t kRoom = 65 + 9 * 10 + 2 + 9 + 60 + 25 + 15 + 10 + 3 * 14 +
                              4 * 8 + 3 * 14 + 3 * 8 + 7;

// Names, kinds, levels, weapons and looks come once a second, and protobuf
// leaves out a field that's empty or zero, which no name, level or kind is,
// so we keep the last ones we had. A player can hold no weapon, and have no
// looks, from before there were any, so those go by the name: a player with
// their name has their weapon, guild, looks and faction too, none included.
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

}  // namespace

std::string Piece(const protocol::Player& player) {
  protocol::World world;
  *world.add_players() = player;
  return world.SerializeAsString();
}

std::string Piece(const protocol::Monster& monster) {
  protocol::World world;
  *world.add_monsters() = monster;
  return world.SerializeAsString();
}

std::string Piece(const protocol::Npc& npc) {
  protocol::World world;
  *world.add_npcs() = npc;
  return world.SerializeAsString();
}

std::string Piece(const protocol::GroundItem& item) {
  protocol::World world;
  *world.add_ground() = item;
  return world.SerializeAsString();
}

std::vector<std::string> Split(const std::vector<std::string_view>& pieces,
                               int64_t sent, std::size_t max_size) {
  std::vector<std::vector<std::string_view>> groups(1);
  std::size_t size = 0;
  for (const std::string_view piece : pieces) {
    if (!groups.back().empty() && size + piece.size() + kRoom > max_size) {
      groups.emplace_back();
      size = 0;
    }
    groups.back().push_back(piece);
    size += piece.size();
  }
  std::vector<std::string> parts;
  for (std::size_t i = 0; i < groups.size(); ++i) {
    protocol::World header;
    header.set_sent(sent);
    header.set_part(static_cast<uint32_t>(i));
    header.set_parts(static_cast<uint32_t>(groups.size()));
    std::string part = header.SerializeAsString();
    for (const std::string_view piece : groups[i]) {
      part.append(piece);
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
  arrived_.insert(part.part());
  for (const protocol::Player& player : part.players()) {
    Update(players_[player.id()], player);
    seen_.insert(player.id());
  }
  for (const protocol::Monster& monster : part.monsters()) {
    Update(monsters_[monster.id()], monster);
    seen_monsters_.insert(monster.id());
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
  for (const protocol::Npc& npc : part.npcs()) {
    npcs_[npc.id()] = {.npc = npc, .sent = part.sent()};
  }
  std::erase_if(npcs_, [this](const auto& npc) {
    return std::chrono::microseconds(sent_ - npc.second.sent) > kNpcTimeout;
  });
  if (part.ground_size() > 0 && part.sent() != ground_sent_) {
    ground_.clear();
    ground_sent_ = part.sent();
  }
  for (const protocol::GroundItem& item : part.ground()) {
    ground_[item.id()] = item;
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
