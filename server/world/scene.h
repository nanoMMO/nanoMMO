#ifndef NANOMMO_SERVER_WORLD_SCENE_H_
#define NANOMMO_SERVER_WORLD_SCENE_H_

#include <chrono>
#include <cstdint>
#include <limits>
#include <memory>
#include <random>
#include <utility>
#include <vector>

#include "common/content/content.h"
#include "common/protocol/messages.h"
#include "common/terrain/terrain.h"
#include "server/world/id_map.h"
#include "server/world/inventory.h"
#include "server/world/units.h"
#include "server/world/walking.h"

namespace nanommo {

/// A reach that walls don't end either.
inline constexpr float kAnyDistance = std::numeric_limits<float>::infinity();

/// What the parts of a World share. It has the ground, the players on it, the
/// time and the random numbers, and collects the notices and events that the
/// server takes after each step.
class Scene {
 public:
  Scene(uint32_t seed, Terrain terrain, std::shared_ptr<const Content> content);

  const Terrain& terrain() const { return terrain_; }
  const Content& content() const { return *content_; }
  const Built& built() const { return built_; }
  void Build(Built built) { built_ = std::move(built); }

  IdMap<Player>& players() { return players_; }
  const IdMap<Player>& players() const { return players_; }

  std::mt19937& rng() { return random_; }

  /// Time since the world began.
  std::chrono::nanoseconds clock() const { return clock_; }
  void Advance(std::chrono::nanoseconds time) { clock_ += time; }

  /// An id for a monster or a unit of the battlefield, which clients see as
  /// monsters.
  uint32_t NextUnit() { return next_unit_++; }

  /// Within reach meters, on the same storey and without a wall between.
  bool Reaches(Position from, Position to, float reach) const;

  void Tell(uint32_t player, Sentence said,
            protocol::Channel channel = protocol::CHANNEL_WORLD);
  void Refuse(uint32_t player, Sentence why);
  Event& Record(Event::Kind kind, uint32_t id, const Player& player);

  std::vector<Notice> TakeNotices();
  std::vector<Event> TakeEvents();

  /// Works the stats out again from what the player wears and has drunk.
  void Dress(Player& player) const;
  void Dismount(Player& player) const;

  /// Ends an emote, fishing and crafting.
  void Interrupt(uint32_t id, Player& player);

  void Heal(uint32_t id, Player& player, int health);

  /// Plays the animation of a skill, without a target.
  void Pose(Player& player, uint32_t skill) const;

  /// Unstackable items get a serial and rolls each, so `count` is 1 for them.
  items::Stack Fresh(const items::Item& item, uint32_t count);

  /// Returns the number that fit.
  uint32_t Give(Inventory& bag, uint32_t item, uint32_t count);

 private:
  Terrain terrain_;
  std::shared_ptr<const Content> content_;
  Built built_;
  IdMap<Player> players_;
  std::mt19937 random_;
  std::chrono::nanoseconds clock_{0};
  uint32_t next_unit_ = 1;
  std::vector<Notice> notices_;
  std::vector<Event> events_;
};

/// Basic attacks take reach, damage and timing from the weapon.
skills::Effect EffectOf(const Player& player, const skills::Skill& skill);

/// Starts the skill where the player stands.
void Begin(Player& player, const skills::Skill& skill);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_SCENE_H_
