#ifndef NANOMMO_SERVER_WORLD_WORLD_H_
#define NANOMMO_SERVER_WORLD_WORLD_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "common/content/content.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"
#include "common/terrain/lands.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"
#include "server/net/interest.h"
#include "server/world/air.h"
#include "server/world/blights.h"
#include "server/world/drops.h"
#include "server/world/duels.h"
#include "server/world/history.h"
#include "server/world/id_map.h"
#include "server/world/inventory.h"
#include "server/world/trades.h"
#include "server/world/walking.h"
#include "server/world/wars.h"

namespace nanommo {

class Field;
struct Contest;
struct Tower;

enum class Motion { kIdle, kWalk, kRun, kAttack, kDead, kSkill };

struct Stats {
  int damage = 0;
  int health = 0;
  int armour = 0;
  const items::Weapon* weapon = nullptr;
  Pace pace;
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
  /// Moved by the server this tick (path, chase or skill) and not by input.
  bool steered = false;
  float input_x = 0.0f;
  float input_z = 0.0f;
  bool input_run = false;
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
  /// Time left of World::kNoMount.
  std::chrono::nanoseconds no_mount{0};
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
  uint32_t emote = 0;
  bool riding = false;
  std::chrono::nanoseconds emote_left{0};
  /// Time left. burn is damage per second.
  std::chrono::nanoseconds burning{0};
  int burn = 0;
  std::chrono::nanoseconds burnt{0};
  /// Time on corrupted ground since it last hurt.
  std::chrono::nanoseconds sickened{0};
};

/// Meters.
inline constexpr float kFireReach = 0.8f;
/// A jump over this height clears the fire.
inline constexpr float kFireTall = 0.6f;
/// Damage per second, and how long it lasts outside the fire.
inline constexpr int kFireBurn = 5;
inline constexpr std::chrono::seconds kFireBurning{3};

inline constexpr std::chrono::milliseconds kPushTime{200};

/// m/s^2. Above Earth's 9.81, which looks floaty for knocked-up monsters.
inline constexpr float kGravity = 14.0f;

/// m/s. Upward speed when a hit without lift lands on an airborne monster.
inline constexpr float kPop = 2.5f;

/// Air time cap, then the launch immunity that follows.
inline constexpr std::chrono::milliseconds kMostInAir{2000};
inline constexpr std::chrono::milliseconds kSteady{2000};

/// Limit of the lag compensation. Covers the interpolation delay and the round
/// trip.
inline constexpr std::chrono::milliseconds kMostRewind{200};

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
  float sight = 0.0f;
  float leash = 0.0f;
  float wander = 0.0f;
  bool swims = false;
  /// m/s.
  float walk_speed = kWalkSpeed;
  float run_speed = kRunSpeed;
  /// The first skill off cooldown and in range replaces the basic attack.
  std::vector<monsters::Skill> skills;
  /// Bosses use the skills of their current phase instead.
  std::vector<monsters::Phase> phases;
  std::size_t phase = 0;
  /// Id of the boss that summoned this add, or 0. Adds don't respawn.
  uint32_t called_by = 0;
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
    kCatch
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
  uint32_t faction = 0;
};

/// The level that health and damage come from.
int FightingLevel(const Player& player);

int MaxHealthOf(const Player& player);

/// Converts a battlefield's health to the scale of the player's level.
int HealthOffTheField(const Player& player, int health);

uint32_t MainHandOf(const Player& player);

/// Item ids of the worn slots but the main hand. The mount counts while riding.
std::vector<uint32_t> WornOf(const Player& player);

struct Thinking {
  std::size_t monsters = 0;
  std::chrono::nanoseconds took{0};
  std::chrono::nanoseconds field{0};
};

class World {
 public:
  static constexpr float kWalkSpeed = nanommo::kWalkSpeed;
  static constexpr float kRunSpeed = nanommo::kRunSpeed;

  /// Fraction of the reach to approach to, a margin for a moving target.
  static constexpr float kCloseIn = 0.8f;

  /// Repath interval while chasing.
  static constexpr std::chrono::milliseconds kChaseAgain{500};

  /// Automatic for monsters. Players have to request it.
  static constexpr std::chrono::seconds kRespawnTime{10};
  /// After a blow to or from another player, in which neither can mount.
  static constexpr std::chrono::seconds kNoMount{10};

  /// Meters.
  static constexpr float kAddsAround = 3.0f;

  /// Percent of a boss's health a player must deal for its rewards.
  static constexpr int kEnoughHelp = 5;

  /// Lead time of the respawn announcement.
  static constexpr std::chrono::seconds kRisesSoon{30};

  static constexpr float kTalkReach = nanommo::kTalkReach;

  /// An NPC goes on this long after the last input that attends to it.
  static constexpr std::chrono::seconds kStays{4};

  static constexpr float kTradeReach = kTalkReach;

  /// Lifetime of an item thrown from a bag. A monster's drops have kLootTime.
  static constexpr std::chrono::minutes kGroundTime{5};
  /// Meters.
  static constexpr float kGroundSight = 64.0f;

  /// The upper bound shrinks from kLatestBite with the fishing level.
  static constexpr std::chrono::milliseconds kSoonestBite{3000};
  static constexpr std::chrono::milliseconds kLatestBite{15000};
  static constexpr std::chrono::milliseconds kReelTime{3000};

  /// Ticks between AI updates of monsters far from all players. 1 s at 20 Hz.
  static constexpr uint64_t kFarTicks = 20;

  /// Copies of a land share content and paths.
  explicit World(
      uint32_t seed = std::mt19937::default_seed, Terrain terrain = Terrain(),
      std::shared_ptr<const Content> content = std::make_shared<Content>(),
      std::shared_ptr<Paths> paths = nullptr);
  ~World();
  World(World&&) noexcept;
  World& operator=(World&&) noexcept;

  void Join(uint32_t id, Player player);

  void SetFires(std::vector<Position> fires) { fires_ = std::move(fires); }

  void SetBlights(Blights blights) { blights_ = std::move(blights); }
  const Blights& blights() const { return blights_; }

  /// burn is damage per second. Overlapping fires keep the higher values.
  void Ignite(uint32_t id, Player& player, int burn,
              std::chrono::nanoseconds lasting);

  void Leave(uint32_t id);

  /// The attack is refused while swimming, once per press.
  void SetInput(uint32_t id, float x, float z, bool run, bool attack = false,
                float rise = 0.0f, uint32_t jumps = 0, bool jump = false,
                uint32_t dashes = 0, float dash_yaw = 0.0f);

  /// Holds a player in the air or in a dash for a tick without an input, which
  /// keeps the curve that their client predicted.
  void Wait(uint32_t id);

  bool InTheAir(uint32_t id) const;
  bool Dashing(uint32_t id) const;

  /// Sets the target of attacks and skills, 0 for none.
  void Pick(uint32_t id, uint32_t monster, uint32_t player = 0);

  /// Not clamped here, Inputs caps it.
  void SetBehind(uint32_t id, std::chrono::nanoseconds behind);

  /// Age of the snapshot that the last input was a response to. Inputs caps it.
  void SetSaw(uint32_t id, std::chrono::nanoseconds ago);

  void Respawn(uint32_t id);

  /// Pathfinds to the nearest reachable point.
  void WalkTo(uint32_t id, Position to);

  /// No permission check, callers do it.
  absl::Status Teleport(uint32_t id, Position to);

  /// Toggles invisibility to monster AI. The server filters the snapshots.
  void Vanish(uint32_t id);

  void Shield(uint32_t id);

  absl::Status GiveItem(uint32_t id, std::string_view item, uint32_t count);

  absl::Status GiveGold(uint32_t id, uint32_t gold);

  absl::Status Deliver(uint32_t id, uint32_t item, uint32_t count,
                       uint32_t price);

  absl::Status Teach(uint32_t id, std::string_view skill);

  void UseSkill(uint32_t id, uint32_t skill);

  static constexpr std::size_t kMostDesigns = 4;

  /// The name has to be 3 to 20 letters and spaces.
  absl::Status Design(uint32_t id, const protocol::Design& design);

  absl::Status Learn(uint32_t id, uint32_t npc, uint32_t skill);

  absl::Status Buy(uint32_t id, uint32_t npc, uint32_t item);

  absl::Status TakeQuest(uint32_t id, uint32_t npc, uint32_t quest);

  /// Counts the NPC as met. Fails for a person already met or of a later stage.
  absl::Status Hear(uint32_t id, uint32_t npc, uint32_t quest);

  absl::Status TurnIn(uint32_t id, uint32_t npc, uint32_t quest);

  absl::Status Enlist(uint32_t id, uint32_t npc);

  /// Stops an NPC in reach for kStays, and turns it to the player. The first
  /// of several players keeps it.
  void Attend(uint32_t id, uint32_t npc);

  void Swear(uint32_t id, const factions::Faction& faction);

  absl::Status MayMarch(uint32_t id, uint32_t npc) const;

  /// NotFound if the player isn't on it.
  absl::Status GiveUp(uint32_t id, uint32_t quest);

  /// Fails for items offered in a trade.
  absl::Status MoveItem(uint32_t id, const protocol::Place& from,
                        const protocol::Place& to, uint32_t count = 0);

  absl::Status DestroyItem(uint32_t id, const protocol::Place& place);

  absl::Status DropItem(uint32_t id, const protocol::Place& place);
  /// Fails if a part of it doesn't fit in the bag, which stays on the ground.
  absl::Status PickUpItem(uint32_t id, uint32_t drop);
  /// Takes all within kGatherReach that the player may take.
  absl::Status PickUpAll(uint32_t id);
  std::vector<protocol::GroundItem> GroundNear(uint32_t id) const;
  /// Without the serial, which is the server's.
  protocol::GroundItem Shown(uint32_t drop, const Dropped& dropped) const;

  absl::Status Craft(uint32_t id, uint32_t recipe);

  void StopCrafting(uint32_t id);

  absl::Status Cast(uint32_t id, Position at);
  absl::Status Reel(uint32_t id);

  /// Returns the chat line for nearby players.
  absl::StatusOr<Sentence> Emote(uint32_t id, uint32_t emote);
  absl::Status Ride(uint32_t id);

  static constexpr uint32_t kMostRolled = 1'000'000;

  /// Uniform in [1, most]. Returns the chat line for nearby players.
  absl::StatusOr<Sentence> Roll(uint32_t id, uint32_t most);

  absl::Status UseItem(uint32_t id, uint32_t slot);

  absl::Status AskToTrade(uint32_t id, std::string_view name);

  absl::Status OfferToTrade(uint32_t id, const protocol::TradeOffer& offer);

  /// revision is the last one the client saw. Returns the partner once done, or
  /// 0.
  absl::StatusOr<uint32_t> ReadyToTrade(uint32_t id, bool ready,
                                        uint32_t revision);

  void CancelTrade(uint32_t id);

  protocol::Trade TradeOf(uint32_t id) const;

  std::set<uint32_t> TakeTradeNews();

  absl::Status AskToDuel(uint32_t id, std::string_view name);

  absl::Status AnswerDuel(uint32_t id, bool yes);

#if defined(Yield)
// winbase.h defines Yield as a macro.
#undef Yield
#endif
  absl::Status Yield(uint32_t id);

  /// Ends the duel without a winner. Returns the opponent's id, or 0.
  uint32_t CallOffDuel(uint32_t id);

  protocol::Duel DuelOf(uint32_t id) const;

  std::set<uint32_t> TakeDuelNews();

  void SetGuild(uint32_t id, uint32_t guild);

  void SetWars(const std::vector<War>& wars);

  /// True in a duel, a guild war or between factions in Campus Martius.
  bool Hostile(uint32_t id, uint32_t other) const;

  std::vector<WarKill> TakeWarKills();

  std::vector<BattleKill> TakeBattleKills();

  std::vector<Capture> TakeCaptures();

  std::vector<Razing> TakeRazings();

  /// By chance the monster is corrupted, and again each time it respawns.
  uint32_t Spawn(Monster monster);

  uint32_t Spawn(Npc npc);

  /// Opens Campus Martius with a neutral warden at each standard.
  void ResetField();

  void Step(std::chrono::nanoseconds time);

  std::vector<Notice> TakeNotices();

  std::vector<Event> TakeEvents();

  const IdMap<Player>& players() const { return players_; }
  const IdMap<Monster>& monsters() const { return monsters_; }
  const std::map<uint32_t, Npc>& npcs() const { return npcs_; }

  /// Whether an NPC went from one cell of the interest grid to another in the
  /// last step.
  bool npcs_crossed() const { return npcs_crossed_; }

  /// nullptr on a battlefield.
  Paths* paths() { return paths_.get(); }
  const Drops& drops() const { return drops_; }
  Drops& drops() { return drops_; }
  /// Within reach meters, on the same storey and without a wall between.
  bool Reaches(Position from, Position to, float reach) const;

  const Terrain& terrain() const { return terrain_; }
  const Field* field() const { return field_.get(); }
  Field* field() { return field_.get(); }

  void Build(Built built) { built_ = std::move(built); }

  const Thinking& thinking() const { return thinking_; }

 private:
  void Dress(Player& player) const;
  bool CanRide(const Player& player) const;
  void Dismount(Player& player) const;
  void Act(uint32_t id, Player& player, std::chrono::nanoseconds time);
  /// Whether the dash of a new press starts in the next Move().
  bool WantsDash(const Player& player) const;
  void Move(Player& player, std::chrono::nanoseconds time);
  /// x and z are the direction, clamped to length 1.
  void Go(Player& player, float x, float z, bool run,
          std::chrono::nanoseconds time);
  /// Moves a dead swimmer with the current and up to the surface.
  void Drift(Player& player, std::chrono::nanoseconds time);

  void Approach(Player& player, float reach, std::chrono::nanoseconds time);
  void Follow(Player& player, std::deque<Position>& way,
              std::chrono::nanoseconds time);
  std::optional<Position> Target(const Player& player, float reach) const;
  /// Lag-compensated position of the other player.
  Position Seen(const Player& player, uint32_t other) const;
  void Aim(Player& player, float reach);
  /// Basic attacks take reach, damage and timing from the weapon.
  skills::Effect EffectOf(const Player& player,
                          const skills::Skill& skill) const;
  /// nullptr if the skill isn't known, is on cooldown or lacks a target.
  const skills::Skill* Usable(const Player& player, uint32_t id) const;
  void Start(Player& player, const skills::Skill& skill);
  /// The blows of a skill split its damage.
  void Land(uint32_t id, Player& player, const skills::Effect& effect,
            const skills::Blow& blow, int index, int blows);
  void Stride(Player& player, const skills::Effect& effect);
  void Burn(uint32_t id, Monster& monster, std::chrono::nanoseconds time);
  void Push(Position from, Monster& monster, float metres);
  /// Returns true while the push lasts.
  bool Slide(Monster& monster, std::chrono::nanoseconds time);
  /// lift is in meters. Negative slams the monster down.
  static void Throw(Monster& monster, float lift);
  /// Returns true while airborne.
  static bool Fly(Monster& monster, std::chrono::nanoseconds time);
  void Hurt(uint32_t id, Player& player, uint32_t monster_id, Monster& monster,
            int damage);
  /// Damages a field boss. No rewards or adds.
  void Wound(uint32_t id, Player& player, uint32_t unit, Monster& warden,
             Contest& contest, int damage);
  void Wound(uint32_t id, Player& player, uint32_t unit, Tower& tower,
             Contest& contest, int damage);
  void Credit(uint32_t id, const Player& player, uint32_t unit, uint32_t kind,
              Contest& contest, int taken, int damage);
  void Settle(std::chrono::nanoseconds time);
  void Raze();
  void Mend(std::chrono::nanoseconds time);
  /// Faction 0 spawns a neutral warden.
  void Raise(const campus::Point& point, uint32_t faction);
  /// Duels stop at 1 health, war damage can kill.
  void Hurt(uint32_t from, uint32_t id, Player& player, int damage);
  const War* WarBetween(const Player& player, const Player& other) const;
  void Heal(uint32_t id, Player& player, int health);
  void Reward(uint32_t id, Player& player, uint32_t monster_id,
              const Monster& monster);
  /// Drops the player's rolls on the ground.
  void Loot(uint32_t id, const Player& player, uint32_t monster_id,
            const Monster& monster);
  /// A free place near `around`, reached on foot.
  Position PlaceNear(Position around);
  absl::Status MayTake(uint32_t id, const Dropped& dropped) const;
  /// Returns what doesn't fit in the bag.
  std::optional<Part> Take(uint32_t id, Player& player, uint32_t drop);
  /// Unstackable items get a serial and rolls each, so `count` is 1 for them.
  items::Stack Fresh(const items::Item& item, uint32_t count);
  /// Returns the number that fit.
  uint32_t Give(Inventory& bag, uint32_t item, uint32_t count);
  absl::StatusOr<Inventory> Made(uint32_t id, const Player& player,
                                 const recipes::Recipe& recipe);
  void Make(uint32_t id, Player& player, std::chrono::nanoseconds time);
  void Train(uint32_t id, Player& player, recipes::Profession profession,
             uint32_t experience);
  void Fish(uint32_t id, Player& player, std::chrono::nanoseconds time);
  void Pose(Player& player, uint32_t skill);
  void Interrupt(uint32_t id, Player& player);
  void Count(uint32_t id, Player& player, const Monster& monster);
  /// side is the monster's faction, or 0 for none.
  void Act(Monster& monster, const std::vector<uint32_t>& around,
           std::chrono::nanoseconds time, uint32_t side = 0);
  /// Separation steering between monsters that chase the same player.
  void Spread();

  void StepNpcs(std::chrono::nanoseconds time);
  void Shift(Monster& monster, float dx, float dz);
  void CallAdds(uint32_t id, std::size_t phase);
  /// Rolls the corruption of a monster that spawns, at full health.
  void Corrupt(Monster& monster);
  /// Shared with the field units, which clients see as monsters.
  uint32_t NextId();
  void Announce(const Monster& boss,
                const std::function<Sentence(Part boss)>& news);
  void Tell(uint32_t player, Sentence said,
            protocol::Channel channel = protocol::CHANNEL_WORLD);
  void Refuse(uint32_t player, Sentence why);
  void Hit(Monster& monster);
  /// Applies armor, at least 1 damage.
  void Hit(uint32_t id, Player& player, uint32_t kind, int blow);

  /// Hits at once, or once Judge() knows whether the player jumped over a low
  /// blow.
  void Strike(uint32_t id, Player& player, const Monster& monster, int blow,
              float low);

  /// Decides the blows by where the players were as they saw them land.
  ///
  /// ```
  ///   server    blow ----- snapshot --+        +-- input --> Judge()
  ///   player                          +- sees -+             in the air:
  ///   missed
  /// ```
  void Judge();
  /// Bypasses armor. monster is a kind, or 0 for none.
  void Suffer(uint32_t id, Player& player, int damage, uint32_t monster);
  void Scorch(uint32_t id, Player& player, std::chrono::nanoseconds time);
  /// Takes a share of the health of a player on corrupted ground.
  void Sicken(uint32_t id, Player& player, std::chrono::nanoseconds time);
  /// Hits players at their current position.
  void LandSkill(const Monster& monster, uint32_t side = 0);
  /// Gives the quests with `starts`, each once per character.
  void GiveStarting(uint32_t id, Player& player);
  Event& Record(Event::Kind kind, uint32_t id, const Player& player);
  /// Expires duel requests and countdowns, and checks the distance to the flag.
  void Referee(std::chrono::nanoseconds time);
  void Lose(uint32_t id);

  Terrain terrain_;
  std::shared_ptr<const Content> content_;
  std::vector<Position> fires_;
  Blights blights_;
  std::shared_ptr<Paths> paths_;
  IdMap<Player> players_;
  IdMap<Monster> monsters_;
  uint32_t next_monster_ = 1;
  std::unique_ptr<Field> field_;
  Built built_;
  std::map<uint32_t, Npc> npcs_;
  uint32_t next_npc_ = 1;
  bool npcs_crossed_ = false;
  Drops drops_;
  std::mt19937 random_;
  std::vector<Notice> notices_;
  std::vector<Event> events_;
  /// Phase changes of this step. The adds spawn after the attacks.
  std::vector<std::pair<uint32_t, std::size_t>> calls_;
  Trades trades_;
  Duels duels_;
  /// By guild id, with an entry for both sides. A guild has one war at a time.
  std::map<uint32_t, War> wars_;
  std::vector<WarKill> war_kills_;
  std::vector<BattleKill> battle_kills_;
  std::vector<Capture> captures_;
  std::vector<Razing> razings_;
  std::chrono::nanoseconds clock_{0};
  /// A low blow by a monster of that kind.
  struct Blow {
    uint32_t player = 0;
    uint32_t kind = 0;
    int damage = 0;
    float low = 0.0f;
    std::chrono::nanoseconds at{0};
  };
  std::vector<Blow> blows_;
  History history_;
  /// Spreads the AI updates of far monsters over the ticks.
  uint64_t steps_ = 0;
  Thinking thinking_;
  Cells players_in_;
  Watched watched_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_WORLD_H_
