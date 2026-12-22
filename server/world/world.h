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
  /// None for a character from before looks, whose id picks theirs.
  std::optional<protocol::Looks> looks;
  uint32_t guild = 0;
  uint32_t faction = 0;
  Coordinate x;
  Coordinate z;
  int storey = 0;
  /// In radians, around the vertical. Zero faces along z, towards the camera.
  float yaw = 0.0f;
  Motion motion = Motion::kIdle;
  uint32_t experience = 0;
  int health = 0;
  int land = 0;
  Inventory inventory;
  Stats stats;
  std::set<uint32_t> skills;
  std::map<uint32_t, std::string> designs;
  /// How many they've killed for each, by the quest's id.
  std::map<uint32_t, uint32_t> quests;
  std::set<uint32_t> quests_done;
  /// Set by quests. A change takes quests_revision to the next.
  std::set<std::string> flags;
  /// Experience by crafting profession.
  std::map<uint32_t, uint32_t> professions;
  uint32_t quests_revision = 0;
  uint32_t target = 0;
  /// Beside target, as players and monsters have ids of their own.
  uint32_t target_player = 0;
  /// How far in the past their client draws everyone else.
  std::chrono::nanoseconds behind{0};
  uint32_t skill = 0;
  std::chrono::nanoseconds cast{0};
  /// As they were when the skill started, whatever's in hand since.
  skills::Effect effect;
  const items::Weapon* cast_weapon = nullptr;
  Coordinate cast_x;
  Coordinate cast_z;
  /// Tells clients that a skill started again right after the last one.
  uint32_t casts = 0;
  /// The swing Space goes into next, or 0 for the first.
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
  /// After /invincible. A game master joins with it on.
  bool invincible = false;
  /// Whether the world moved them this tick, and not their keys.
  bool steered = false;
  float input_x = 0.0f;
  float input_z = 0.0f;
  bool input_run = false;
  bool input_attack = false;
  /// A skill the player asked for, which waits until they're free.
  uint32_t input_skill = 0;
  uint32_t crafting = 0;
  std::chrono::nanoseconds crafted{0};
  std::optional<Position> fishing;
  std::chrono::nanoseconds bite{0};
  std::chrono::nanoseconds fished{0};
  uint32_t emote = 0;
  bool riding = false;
  std::chrono::nanoseconds emote_left{0};
  /// How long until the fire on them goes out, and its damage a second.
  std::chrono::nanoseconds burning{0};
  int burn = 0;
  std::chrono::nanoseconds burnt{0};
};

/// In meters.
inline constexpr float kFireReach = 0.8f;
/// Damage a second, and how long it goes on once they're out of the fire.
inline constexpr int kFireBurn = 5;
inline constexpr std::chrono::seconds kFireBurning{3};

inline constexpr std::chrono::milliseconds kPushTime{200};

/// More than the Earth's, which leaves monsters floating.
inline constexpr float kGravity = 14.0f;

/// In m/s, for a blow without a lift on a monster in the air.
inline constexpr float kPop = 2.5f;

/// The most time in the air, and then the time it can't be thrown.
inline constexpr std::chrono::milliseconds kMostInAir{2000};
inline constexpr std::chrono::milliseconds kSteady{2000};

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
  /// In meters.
  float reach = 0.0f;
  float sight = 0.0f;
  float leash = 0.0f;
  float wander = 0.0f;
  /// In m/s.
  float walk_speed = kWalkSpeed;
  float run_speed = kRunSpeed;
  /// The first one that's ready and in range goes in place of a swing.
  std::vector<monsters::Skill> skills;
  /// For a boss, which uses the skills of the phase it's in.
  std::vector<monsters::Phase> phases;
  std::size_t phase = 0;
  /// The boss that called this add, or 0. An add doesn't come back to life.
  uint32_t called_by = 0;
  Coordinate home_x;
  Coordinate home_z;
  int home_storey = 0;
  Coordinate target_x;
  Coordinate target_z;
  std::chrono::nanoseconds rest{0};
  uint32_t prey = 0;
  /// By a castle's stairs and doors, found again after way_left.
  std::vector<Position> way;
  std::chrono::nanoseconds way_left{0};
  /// Damage taken from each player, by their id.
  std::map<uint32_t, int> threat;
  bool evading = false;
  std::chrono::nanoseconds swing{0};
  /// The shape stays where it was aimed, for players to step out of it.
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
  /// In meters and m/s, while it's in the air.
  float height = 0.0f;
  float rise = 0.0f;
  /// How long it's been in the air, and until it can be thrown again.
  std::chrono::nanoseconds in_air{0};
  std::chrono::nanoseconds steady{0};
  /// The time since it last thought, which it gets when it next does.
  std::chrono::nanoseconds missed{0};
  /// The player whose fire burns it.
  uint32_t burnt_by = 0;
  int burn = 0;
  std::chrono::nanoseconds burning{0};
  std::chrono::nanoseconds chilled{0};

  bool boss() const { return !phases.empty(); }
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
  /// Prices in gold, by the item's id.
  std::map<uint32_t, uint32_t> sells;
};

/// Where a player, a monster or an NPC is.
template <typename Unit>
Position At(const Unit& unit) {
  return {.x = unit.x, .z = unit.z, .storey = unit.storey};
}

template <typename Unit>
void MoveTo(Unit& unit, Position at) {
  unit.x = at.x;
  unit.z = at.z;
  unit.storey = at.storey;
}

struct Notice {
  uint32_t player = 0;
  std::string text;
  protocol::Message message;
  /// CHANNEL_LAND for what everyone in the land hears.
  protocol::Channel channel = protocol::CHANNEL_WORLD;
  bool refused = false;
};

Part Of(const Npc& npc);

/// A player killed by one of another faction in Campus Martius.
struct BattleKill {
  uint32_t killer = 0;
  uint32_t victim = 0;
  uint32_t faction = 0;
};

/// Whether the two players fight for different factions in this land.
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
  /// Copies fills this in.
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

int MaxHealthOf(const Player& player);

uint32_t MainHandOf(const Player& player);

/// From the off hand to the pet.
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

  /// The share of the reach a run-up goes to, in case the monster steps back.
  static constexpr float kCloseIn = 0.8f;

  /// How often a run-up finds its way round what's between them again.
  static constexpr std::chrono::milliseconds kChaseAgain{500};

  /// A monster comes back after this, and a player when they ask to.
  static constexpr std::chrono::seconds kRespawnTime{10};

  /// In meters.
  static constexpr float kAddsAround = 3.0f;

  /// In percent of a boss's health, for its experience and loot.
  static constexpr int kEnoughHelp = 5;

  /// How long before a boss comes back its land hears about it.
  static constexpr std::chrono::seconds kRisesSoon{30};

  static constexpr float kTalkReach = nanommo::kTalkReach;

  static constexpr float kTradeReach = kTalkReach;

  static constexpr std::chrono::minutes kGroundTime{5};
  /// In meters.
  static constexpr float kGroundSight = 64.0f;

  /// At level 1 it takes up to kLatestBite.
  static constexpr std::chrono::milliseconds kSoonestBite{3000};
  static constexpr std::chrono::milliseconds kLatestBite{15000};
  static constexpr std::chrono::milliseconds kReelTime{3000};

  /// A second, at 20 ticks a second.
  static constexpr uint64_t kFarTicks = 20;

  /// Copies of a land share its content and paths.
  explicit World(
      uint32_t seed = std::mt19937::default_seed, Terrain terrain = Terrain(),
      std::shared_ptr<const Content> content = std::make_shared<Content>(),
      std::shared_ptr<Paths> paths = nullptr);
  ~World();
  World(World&&) noexcept;
  World& operator=(World&&) noexcept;

  void Join(uint32_t id, Player player);

  void SetFires(std::vector<Position> fires) { fires_ = std::move(fires); }

  /// Burn is damage a second. The longer and the hotter of two fires count.
  void Ignite(uint32_t id, Player& player, int burn,
              std::chrono::nanoseconds lasting);

  void Leave(uint32_t id);

  void SetInput(uint32_t id, float x, float z, bool run, bool attack = false);

  /// Picks what swings and skills go for, or 0 for no target.
  void Pick(uint32_t id, uint32_t monster, uint32_t player = 0);

  /// Inputs caps how far back a client can ask for.
  void SetBehind(uint32_t id, std::chrono::nanoseconds behind);

  void Respawn(uint32_t id);

  /// Goes as near as the way does if the place can't be reached.
  void WalkTo(uint32_t id, Position to);

  /// Doesn't check who's asking, which is up to the caller.
  absl::Status Teleport(uint32_t id, Position to);

  /// Turns /invisible on or off for the monsters. The server hides the player.
  void Vanish(uint32_t id);

  void Shield(uint32_t id);

  absl::Status GiveItem(uint32_t id, std::string_view item, uint32_t count);

  absl::Status GiveGold(uint32_t id, uint32_t gold);

  absl::Status Deliver(uint32_t id, uint32_t item, uint32_t count,
                       uint32_t price);

  absl::Status Teach(uint32_t id, std::string_view skill);

  void UseSkill(uint32_t id, uint32_t skill);

  static constexpr std::size_t kMostDesigns = 4;

  /// The name takes 3 to 20 letters and spaces.
  absl::Status Design(uint32_t id, const protocol::Design& design);

  absl::Status Learn(uint32_t id, uint32_t npc, uint32_t skill);

  absl::Status Buy(uint32_t id, uint32_t npc, uint32_t item);

  absl::Status TakeQuest(uint32_t id, uint32_t npc, uint32_t quest);

  absl::Status TurnIn(uint32_t id, uint32_t npc, uint32_t quest);

  absl::Status Enlist(uint32_t id, uint32_t npc);

  void Swear(uint32_t id, const factions::Faction& faction);

  absl::Status MayMarch(uint32_t id, uint32_t npc) const;

  /// A NotFound error says they're not on it.
  absl::Status GiveUp(uint32_t id, uint32_t quest);

  /// Items offered in a trade can't be moved.
  absl::Status MoveItem(uint32_t id, const protocol::Place& from,
                        const protocol::Place& to, uint32_t count = 0);

  absl::Status DestroyItem(uint32_t id, const protocol::Place& place);

  absl::Status DropItem(uint32_t id, const protocol::Place& place);
  absl::Status PickUpItem(uint32_t id, uint32_t ground);
  std::vector<protocol::GroundItem> GroundNear(uint32_t id) const;

  absl::Status Craft(uint32_t id, uint32_t recipe);

  void StopCrafting(uint32_t id);

  absl::Status Cast(uint32_t id, Position at);
  absl::Status Reel(uint32_t id);

  /// Returns what the players nearby read.
  absl::StatusOr<Sentence> Emote(uint32_t id, uint32_t emote);
  absl::Status Ride(uint32_t id);

  static constexpr uint32_t kMostRolled = 1'000'000;

  /// Rolls from 1 to most. Returns what the players nearby read.
  absl::StatusOr<Sentence> Roll(uint32_t id, uint32_t most);

  absl::Status UseItem(uint32_t id, uint32_t slot);

  absl::Status AskToTrade(uint32_t id, std::string_view name);

  absl::Status OfferToTrade(uint32_t id, const protocol::TradeOffer& offer);

  /// The revision is the one they saw. Returns who they traded with, or 0.
  absl::StatusOr<uint32_t> ReadyToTrade(uint32_t id, bool ready,
                                        uint32_t revision);

  void CancelTrade(uint32_t id);

  protocol::Trade TradeOf(uint32_t id) const;

  std::set<uint32_t> TakeTradeNews();

  absl::Status AskToDuel(uint32_t id, std::string_view name);

  absl::Status AnswerDuel(uint32_t id, bool yes);

#if defined(Yield)
// winbase.h defines it, from 16-bit Windows.
#undef Yield
#endif
  absl::Status Yield(uint32_t id);

  /// Ends the duel without a winner. Returns who it was with, or 0.
  uint32_t CallOffDuel(uint32_t id);

  protocol::Duel DuelOf(uint32_t id) const;

  std::set<uint32_t> TakeDuelNews();

  void SetGuild(uint32_t id, uint32_t guild);

  void SetWars(const std::vector<War>& wars);

  /// Whether the player may hurt the other in a duel, a war or Campus Martius.
  bool Hostile(uint32_t id, uint32_t other) const;

  std::vector<WarKill> TakeWarKills();

  std::vector<BattleKill> TakeBattleKills();

  std::vector<Capture> TakeCaptures();

  std::vector<Razing> TakeRazings();

  uint32_t Spawn(Monster monster);

  uint32_t Spawn(Npc npc);

  /// Opens Campus Martius, with a warden at each standard that isn't held.
  void ResetField();

  void Step(std::chrono::nanoseconds time);

  std::vector<Notice> TakeNotices();

  std::vector<Event> TakeEvents();

  const IdMap<Player>& players() const { return players_; }
  const IdMap<Monster>& monsters() const { return monsters_; }
  const std::map<uint32_t, Npc>& npcs() const { return npcs_; }
  const Terrain& terrain() const { return terrain_; }
  const Field* field() const { return field_.get(); }
  Field* field() { return field_.get(); }

  void Build(Built built) { built_ = std::move(built); }

  const Thinking& thinking() const { return thinking_; }

 private:
  struct Dropped {
    protocol::GroundItem item;
    std::chrono::nanoseconds expires{0};
  };

  void Dress(Player& player) const;
  bool CanRide(const Player& player) const;
  void Dismount(Player& player) const;
  void Act(uint32_t id, Player& player, std::chrono::nanoseconds time);
  void Move(Player& player, std::chrono::nanoseconds time);
  /// Moves at most a step of the speed, less for a direction shorter than 1.
  void Go(Player& player, float x, float z, bool run,
          std::chrono::nanoseconds time);
  void Approach(Player& player, float reach, std::chrono::nanoseconds time);
  void Follow(Player& player, std::deque<Position>& way,
              std::chrono::nanoseconds time);
  std::optional<Position> Target(const Player& player, float reach) const;
  /// Within that many meters, with no floor or wall between.
  bool Reaches(Position from, Position to, float reach) const;
  /// Where the player's client drew the other one at the time.
  Position Seen(const Player& player, uint32_t other) const;
  void Aim(Player& player, float reach);
  /// A swing takes its reach, damage and timing from the weapon in hand.
  skills::Effect EffectOf(const Player& player,
                          const skills::Skill& skill) const;
  /// The skill, if it's known, ready and has the target it needs, or nullptr.
  const skills::Skill* Usable(const Player& player, uint32_t id) const;
  void Start(Player& player, const skills::Skill& skill);
  /// The blows of a skill share its damage.
  void Land(uint32_t id, Player& player, const skills::Effect& effect,
            const skills::Blow& blow, int index, int blows);
  void Stride(Player& player, const skills::Effect& effect);
  void Burn(uint32_t id, Monster& monster, std::chrono::nanoseconds time);
  void Push(const Player& player, Monster& monster, float metres);
  /// Returns whether the push is still going on.
  bool Slide(Monster& monster, std::chrono::nanoseconds time);
  /// In meters. A negative lift throws it down.
  static void Throw(Monster& monster, float lift);
  /// Returns whether it's still in the air.
  static bool Fly(Monster& monster, std::chrono::nanoseconds time);
  void Hurt(uint32_t id, Player& player, uint32_t monster_id, Monster& monster,
            int damage);
  /// A blow on a boss of the field, which gives no reward and calls no adds.
  void Wound(uint32_t id, Player& player, uint32_t unit, Monster& warden,
             Contest& contest, int damage);
  void Wound(uint32_t id, Player& player, uint32_t unit, Tower& tower,
             Contest& contest, int damage);
  void Credit(uint32_t id, const Player& player, uint32_t unit, uint32_t kind,
              Contest& contest, int taken, int damage);
  void Settle(std::chrono::nanoseconds time);
  void Raze();
  void Mend(std::chrono::nanoseconds time);
  /// A faction of 0 makes it a warden.
  void Raise(const campus::Point& point, uint32_t faction);
  /// A blow in a duel leaves one health, and one in a war can kill.
  void Hurt(uint32_t from, uint32_t id, Player& player, int damage);
  const War* WarBetween(const Player& player, const Player& other) const;
  void Heal(uint32_t id, Player& player, int health);
  void Reward(uint32_t id, Player& player, const Monster& monster);
  void Loot(uint32_t id, Player& player, const Monster& monster);
  /// Returns how many fitted.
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
  /// A side of 0 fights for no faction.
  void Act(Monster& monster, const std::vector<uint32_t>& around,
           std::chrono::nanoseconds time, uint32_t side = 0);
  /// Moves apart the monsters round a player, in a ring.
  void Spread();
  void Shift(Monster& monster, float dx, float dz);
  void CallAdds(uint32_t id, std::size_t phase);
  /// Units of the field share these ids, as clients see them as monsters.
  uint32_t NextId();
  void Announce(const Monster& boss,
                const std::function<Sentence(Part boss)>& news);
  void Tell(uint32_t player, Sentence said,
            protocol::Channel channel = protocol::CHANNEL_WORLD);
  void Refuse(uint32_t player, Sentence why);
  void Hit(Monster& monster);
  /// Armor takes some of the blow, down to one.
  void Hit(uint32_t id, Player& player, const Monster& monster, int blow);
  /// Armor doesn't take it. The monster is a kind, or 0 for none.
  void Suffer(uint32_t id, Player& player, int damage, uint32_t monster);
  void Scorch(uint32_t id, Player& player, std::chrono::nanoseconds time);
  /// Hurts players by where they stand now, not when it was aimed.
  void LandSkill(const Monster& monster, uint32_t side = 0);
  Event& Record(Event::Kind kind, uint32_t id, const Player& player);
  /// Runs after everyone's acted, for asks, countdowns and flags out of reach.
  void Referee(std::chrono::nanoseconds time);
  void Lose(uint32_t id);

  Terrain terrain_;
  std::shared_ptr<const Content> content_;
  std::vector<Position> fires_;
  std::shared_ptr<Paths> paths_;
  IdMap<Player> players_;
  IdMap<Monster> monsters_;
  uint32_t next_monster_ = 1;
  std::unique_ptr<Field> field_;
  Built built_;
  std::map<uint32_t, Npc> npcs_;
  uint32_t next_npc_ = 1;
  std::map<uint32_t, Dropped> ground_;
  uint32_t next_ground_ = 1;
  std::mt19937 random_;
  std::vector<Notice> notices_;
  std::vector<Event> events_;
  /// The bosses that changed phase this step. Their adds come after the blows.
  std::vector<std::pair<uint32_t, std::size_t>> calls_;
  Trades trades_;
  Duels duels_;
  /// By guild, with both sides in it, as a guild is in one war at a time.
  std::map<uint32_t, War> wars_;
  std::vector<WarKill> war_kills_;
  std::vector<BattleKill> battle_kills_;
  std::vector<Capture> captures_;
  std::vector<Razing> razings_;
  std::chrono::nanoseconds clock_{0};
  History history_;
  /// Spreads the thinking of the far monsters over the ticks.
  uint64_t steps_ = 0;
  Thinking thinking_;
  Cells players_in_;
  Watched watched_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_WORLD_H_
