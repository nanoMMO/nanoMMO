#ifndef NANOMMO_SERVER_WORLD_UNITS_H_
#define NANOMMO_SERVER_WORLD_UNITS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "common/content/content.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"
#include "common/terrain/lands.h"
#include "server/world/air.h"
#include "server/world/inventory.h"
#include "server/world/walking.h"

// The players, monsters and NPCs of a world, and what it reports of them.

namespace nanommo {

enum class Motion { kIdle, kWalk, kRun, kAttack, kDead, kSkill, kBack };

struct Stats {
  int damage = 0;
  int health = 0;
  int armour = 0;
  /// Percentage points, see items::Stat.
  int critical = 0;
  int accuracy = 0;
  int dodge = 0;
  const items::Weapon* weapon = nullptr;
  skills::Skill::Grip grip = skills::Skill::ANY;
  Pace pace;
};

/// A harvest in progress, by swings of Resource.pose.
struct Harvest {
  /// ResourceNode id, or 0 for none.
  uint32_t node = 0;
  /// Item id of the tool, or 0 for bare hands.
  uint32_t tool = 0;
  /// Swings left, with the current one, out of `takes`.
  int swings = 0;
  int takes = 0;
};

/// Of a player on a Seat, or on the way there and back.
struct Sitting {
  /// Seat id, or 0 for one who stands.
  uint32_t seat = 0;
  /// Where they stood, which is where they get up to.
  Position from;
  Position at;
  /// Of the way from `from` to `at`.
  float share = 0.0f;
  bool rises = false;
};

/// Of a player who watches a cinematic, see Audience.
struct Shelter {
  std::chrono::nanoseconds left{0};
  std::chrono::nanoseconds since{0};

  bool on() const { return left > std::chrono::nanoseconds::zero(); }
};

struct Player {
  std::string name;
  /// nullopt for characters from before looks, which derive them from the id.
  std::optional<protocol::Looks> looks;
  uint32_t guild = 0;
  uint32_t faction = 0;
  Coordinate x;
  Coordinate z;
  int storey = 0;
  /// Position::height.
  Coordinate height;
  /// Radians around the vertical, 0 faces +z.
  float yaw = 0.0f;
  Motion motion = Motion::kIdle;
  uint32_t experience = 0;
  /// Level for health and damage on a battlefield, 0 for the player's level.
  int fights_at = 0;
  int health = 0;
  int land = 0;
  Inventory inventory;
  Stats stats;
  std::set<uint32_t> skills;
  std::map<uint32_t, std::string> designs;
  /// Progress by quest id, see ReachedOf() in common/content/quests.h.
  std::map<uint32_t, uint32_t> quests;
  std::set<uint32_t> quests_done;
  /// Set by quests. A change bumps quests_revision.
  std::set<std::string> flags;
  /// Experience by crafting profession.
  std::map<uint32_t, uint32_t> professions;
  uint32_t quests_revision = 0;
  uint32_t target = 0;
  /// Separate from target, since player and monster ids overlap.
  uint32_t target_player = 0;
  /// Picked last. They become the targets above once no skill is under way.
  uint32_t picked = 0;
  uint32_t picked_player = 0;
  /// Interpolation delay of the client, used for lag compensation.
  std::chrono::nanoseconds behind{0};
  uint32_t skill = 0;
  std::chrono::nanoseconds cast{0};
  /// Captured when the skill started.
  skills::Effect effect;
  const items::Weapon* cast_weapon = nullptr;
  Coordinate cast_x;
  Coordinate cast_z;
  /// Middle of Effect.blast. Set by the first hit.
  std::optional<Position> blast;
  /// Incremented per cast, so clients detect a repeat.
  uint32_t casts = 0;
  /// Next skill of the combo, or 0 for the first.
  uint32_t chain = 0;
  std::chrono::nanoseconds chain_left{0};
  std::map<uint32_t, std::chrono::nanoseconds> cooldowns;
  std::map<uint32_t, std::chrono::nanoseconds> item_cooldowns;
  std::map<uint32_t, std::chrono::nanoseconds> boosts;
  std::chrono::nanoseconds respawn{0};
  std::deque<Position> way;
  std::deque<Position> chase;
  std::chrono::nanoseconds chase_left{0};
  bool unseen = false;
  /// Toggled by /invincible. On at join for game masters.
  bool invincible = false;
  Shelter shelter;
  /// Moved by the server this tick (path, chase or skill) and not by input.
  bool steered = false;
  float input_x = 0.0f;
  float input_z = 0.0f;
  bool input_run = false;
  bool input_back = false;
  /// Dives at -1 and rises at 1. Used while swimming.
  float input_rise = 0.0f;
  bool input_attack = false;
  /// See Keys in air.h. The first counts of a connection are a start, not a
  /// press.
  uint32_t input_jumps = 0;
  bool input_jump = false;
  uint32_t input_dashes = 0;
  float input_dash_yaw = 0.0f;
  bool counts_presses = false;
  Air air;
  /// No input came for this tick.
  bool waits = false;
  /// Time since it last walked, see Bodies.
  std::chrono::nanoseconds stood{0};
  /// Time left of World::kNoMount.
  std::chrono::nanoseconds no_mount{0};
  /// Time since a blow to or from the player, or a monster hunting them.
  std::chrono::nanoseconds calm{0};
  /// Server time of the monsters that the player saw at the last input, and of
  /// that input.
  std::chrono::nanoseconds saw{0};
  std::chrono::nanoseconds heard{0};
  /// Queued until the current skill ends.
  uint32_t input_skill = 0;
  uint32_t crafting = 0;
  std::chrono::nanoseconds crafted{0};
  std::optional<Position> fishing;
  std::chrono::nanoseconds bite{0};
  std::chrono::nanoseconds fished{0};
  Harvest harvest;
  uint32_t emote = 0;
  Sitting sitting;
  bool riding = false;
  std::chrono::nanoseconds emote_left{0};
  /// Time left. burn is damage per second.
  std::chrono::nanoseconds burning{0};
  int burn = 0;
  std::chrono::nanoseconds burnt{0};
  /// Time on corrupted ground since it last hurt.
  std::chrono::nanoseconds sickened{0};

  /// Whether blows, fire and corrupted ground do nothing to them.
  bool Unharmed() const { return invincible || shelter.on(); }
  /// Whether monsters leave them alone.
  bool Unnoticed() const { return unseen || shelter.on(); }
};

/// Meters.
inline constexpr float kFireReach = 0.8f;
/// A jump over this height clears the fire.
inline constexpr float kFireTall = 0.6f;
/// Damage per second, and how long it lasts outside the fire.
inline constexpr int kFireBurn = 5;
inline constexpr std::chrono::seconds kFireBurning{3};

inline constexpr std::chrono::milliseconds kPushTime{200};

/// Meters. A shorter push is a nudge, which takes no luck.
inline constexpr float kKnockback = 0.5f;

/// Meters that pushes move a monster by in all, whoever they come from. It
/// stands firm after them until kSteady has gone by without one.
inline constexpr float kMostPushed = 1.5f;

/// m/s^2. Above Earth's 9.81, which looks floaty for knocked-up monsters.
inline constexpr float kGravity = 14.0f;

/// m/s. Upward speed when a hit without lift lands on an airborne monster.
inline constexpr float kPop = 2.5f;

/// Air time cap, then the immunity that follows to launches, as to pushes.
inline constexpr std::chrono::milliseconds kMostInAir{2000};
inline constexpr std::chrono::milliseconds kSteady{2000};

/// Limit of the lag compensation. Covers the interpolation delay and the round
/// trip.
inline constexpr std::chrono::milliseconds kMostRewind{200};

/// Of a monster between two strolls, without a rest of its kind.
inline constexpr std::chrono::milliseconds kLongestRest{6000};

struct Monster {
  uint32_t kind = 0;
  Coordinate x;
  Coordinate z;
  int storey = 0;
  float yaw = 0.0f;
  Motion motion = Motion::kIdle;
  int level = 1;
  int health = 0;
  int max_health = 0;
  uint32_t experience = 0;
  int damage = 0;
  std::chrono::nanoseconds swing_time{0};
  std::chrono::nanoseconds hit_time{0};
  /// Meters.
  float reach = 0.0f;
  /// See monsters::Fight.
  float low = 0.0f;
  /// Radius of the body, added to the reach of a player.
  float girth = 0.0f;
  /// See monsters::Fight.
  int accuracy = 0;
  int dodge = 0;
  float sight = 0.0f;
  float leash = 0.0f;
  float wander = 0.0f;
  bool swims = false;
  /// Hunts nobody and takes no damage.
  bool peaceful = false;
  /// m/s.
  float walk_speed = kWalkSpeed;
  float run_speed = kRunSpeed;
  /// Radians a second as it strolls. 0 to face its way at once.
  float turn_rate = 0.0f;
  /// Between two strolls. The shortest is a third of it.
  std::chrono::milliseconds longest_rest = kLongestRest;
  /// The first skill off cooldown and in range replaces the basic attack.
  std::vector<monsters::Skill> skills;
  /// Bosses use the skills of their current phase instead.
  std::vector<monsters::Phase> phases;
  std::size_t phase = 0;
  /// Id of the boss that summoned this add, or 0. Adds don't respawn.
  uint32_t called_by = 0;
  /// Doesn't respawn, and is gone at the end of its respawn time.
  bool once = false;
  bool corrupted = false;
  /// max_health without the corruption.
  int sound_health = 0;
  Coordinate home_x;
  Coordinate home_z;
  int home_storey = 0;
  Coordinate target_x;
  Coordinate target_z;
  std::chrono::nanoseconds rest{0};
  uint32_t prey = 0;
  /// Corners that it runs along between fights, which moves its home with it.
  /// Empty for one that stays around its home.
  std::vector<Position> march;
  /// Path through castle stairs and doors, recomputed once way_left runs out.
  std::vector<Position> way;
  std::chrono::nanoseconds way_left{0};
  /// Damage dealt by player id.
  std::map<uint32_t, int> threat;
  bool evading = false;
  std::chrono::nanoseconds swing{0};
  /// The area is fixed at cast start.
  monsters::Skill casting;
  std::chrono::nanoseconds cast{0};
  Coordinate cast_x;
  Coordinate cast_z;
  int cast_storey = 0;
  std::map<uint32_t, std::chrono::nanoseconds> cooldowns;
  std::chrono::nanoseconds respawn_time{0};
  std::chrono::nanoseconds respawn{0};
  Coordinate pushed_from_x;
  Coordinate pushed_from_z;
  float push_x = 0.0f;
  float push_z = 0.0f;
  std::chrono::nanoseconds pushed = kPushTime;
  /// Meters it was pushed by, and the time until they are forgotten.
  float shoved = 0.0f;
  std::chrono::nanoseconds firm{0};
  /// Meters off the ground, thrown by a skill, and m/s.
  float height = 0.0f;
  float rise = 0.0f;
  /// Time in the air, and what is left of the launch immunity.
  std::chrono::nanoseconds in_air{0};
  std::chrono::nanoseconds steady{0};
  /// Time since the last Act, passed to the next one.
  std::chrono::nanoseconds missed{0};
  /// Player credited with the burn damage.
  uint32_t burnt_by = 0;
  int burn = 0;
  std::chrono::nanoseconds burning{0};
  std::chrono::nanoseconds chilled{0};

  bool boss() const { return !phases.empty(); }
};

/// Corner of the round that an NPC walks.
struct Corner {
  Position at;
  std::chrono::nanoseconds rest{0};
  /// Radians, during the rest. nullopt keeps the way it came.
  std::optional<float> yaw;
};

struct Npc {
  std::string name;
  uint32_t kind = 0;
  Coordinate x;
  Coordinate z;
  int storey = 0;
  float yaw = 0.0f;
  bool talks = false;
  std::set<uint32_t> teaches;
  /// Price in gold by item id.
  std::map<uint32_t, uint32_t> sells;
  /// m/s.
  float pace = kPace;
  /// Ends at the place of the NPC. Empty for one that stays there.
  std::vector<Corner> round;
  /// Index into round of the corner that it goes to, or will after a rest.
  std::size_t next = 0;
  std::chrono::nanoseconds rest{0};
  bool walks = false;
  /// Radians, once no player holds it up.
  float heading = 0.0f;
  /// Player that has its window open, and how much longer it stays for them.
  uint32_t with = 0;
  std::chrono::nanoseconds stays{0};
  /// The player that it has turned to.
  uint32_t heeds = 0;
  /// Clients need another entry this tick.
  bool news = false;
};

template <typename Unit>
Position At(const Unit& unit) {
  return {.x = unit.x, .z = unit.z, .storey = unit.storey};
}

inline Position At(const Player& player) {
  return {.x = player.x,
          .z = player.z,
          .storey = player.storey,
          .height = player.height};
}

/// Where a player stands once they get up, or where they are.
inline Position FeetOf(const Player& player) {
  return player.sitting.seat != 0 ? player.sitting.from : At(player);
}

template <typename Unit>
void MoveTo(Unit& unit, Position at) {
  unit.x = at.x;
  unit.z = at.z;
  unit.storey = at.storey;
}

inline void MoveTo(Player& player, Position at) {
  player.x = at.x;
  player.z = at.z;
  player.storey = at.storey;
  player.height = at.height;
}

struct Notice {
  uint32_t player = 0;
  std::string text;
  protocol::Message message;
  /// CHANNEL_LAND for announcements to the whole land.
  protocol::Channel channel = protocol::CHANNEL_WORLD;
  bool refused = false;
};

Part Of(const Npc& npc);

/// A kill between factions in Campus Martius.
struct BattleKill {
  uint32_t killer = 0;
  uint32_t victim = 0;
  uint32_t faction = 0;
};

/// True if the players are of different factions in Campus Martius.
bool Rivals(const Player& player, const Player& other);

struct Capture {
  uint32_t point = 0;
  uint32_t from = 0;
  uint32_t to = 0;
};

struct Razing {
  uint32_t from = 0;
  uint32_t to = 0;
  bool last = false;
};

struct Event {
  enum class Kind {
    kKill,
    kDeath,
    kLoot,
    kPrize,
    kLevel,
    kTake,
    kTurnIn,
    kUse,
    kHit,
    kHurt,
    kHeal,
    kCraft,
    kCapture,
    kTower,
    kCatch,
    kHarvest
  };
  Kind kind = Kind::kKill;
  std::string player;
  uint32_t player_id = 0;
  int land = 0;
  /// Set by Copies.
  uint32_t copy = 0;
  Coordinate x;
  Coordinate z;
  uint32_t monster = 0;
  uint32_t monster_id = 0;
  uint32_t item = 0;
  uint32_t count = 0;
  uint32_t quest = 0;
  uint32_t level = 0;
  uint32_t amount = 0;
  /// Of a kHit, or a kHurt by a player.
  protocol::HitResult result = protocol::HIT_NORMAL;
  /// Of a kHit that was rolled.
  std::optional<protocol::Roll> roll;
  uint32_t faction = 0;
  /// Player id of who struck a hurt player, or 0 for a monster.
  uint32_t striker = 0;
  /// What a player died of, for that player.
  Sentence cause;
};

/// The level that health and damage come from.
int FightingLevel(const Player& player);

int MaxHealthOf(const Player& player);

/// Converts a battlefield's health to the scale of the player's level.
int HealthOffTheField(const Player& player, int health);

uint32_t MainHandOf(const Player& player);

/// Item ids of the worn slots but the main hand. The mount counts while riding.
std::vector<uint32_t> WornOf(const Player& player);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_UNITS_H_
