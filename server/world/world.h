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
#include "common/terrain/ground.h"
#include "common/terrain/lands.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"
#include "server/world/audience.h"
#include "server/world/bags.h"
#include "server/world/battlefield.h"
#include "server/world/blights.h"
#include "server/world/bodies.h"
#include "server/world/cells.h"
#include "server/world/delve.h"
#include "server/world/dueling.h"
#include "server/world/guild_wars.h"
#include "server/world/history.h"
#include "server/world/id_map.h"
#include "server/world/professions.h"
#include "server/world/quests.h"
#include "server/world/rolls.h"
#include "server/world/scene.h"
#include "server/world/seating.h"
#include "server/world/townsfolk.h"
#include "server/world/trading.h"
#include "server/world/units.h"

namespace nanommo {

struct Contest;
struct Side;
struct Tower;

struct Thinking {
  std::size_t monsters = 0;
  std::chrono::nanoseconds took{0};
  std::chrono::nanoseconds field{0};
};

/// A copy of a land with its players and monsters, by the rules of the game. It
/// knows neither clients nor storage, and the client runs one offline.
///
/// ```
///  World            Join, Leave, input, movement, skills, monsters, Step()
///    |
///    +-- Trading       offers and swaps           <-- Bags, Professions
///    +-- Dueling       requests, the flag, the winner
///    +-- GuildWars     wars here, and kills in them
///    +-- Bags          items worn, used, dropped and picked up
///    +-- Professions   crafting, fishing and harvests
///    +-- Seating       benches, chairs and thrones that players sit on
///    +-- Townsfolk     NPCs, lessons, wares       <-- Quests
///    +-- Quests        taken, counted, turned in
///    +-- Audience      cinematics, and the shelter while one plays
///    +-- Battlefield   standards and towers of Campus Martius
///    +-- Delve         stages of a dungeon, which open its doors
///    |
///    +--> Scene        ground, players, clock, notices, events
/// ```
///
/// World and its parts reach the players through Scene.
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

  /// Least time until a monster of a dungeon with stages is back.
  static constexpr std::chrono::seconds kRoomStaysClear{180};

  /// Until the body of a monster that a wrong device woke is gone.
  static constexpr std::chrono::seconds kWokenLies{20};
  /// Directions around the device that are tried for them.
  static constexpr int kPlacesToWake = 24;

  /// Percent of a boss's health a player must deal for its rewards.
  static constexpr int kEnoughHelp = 5;

  /// Lead time of the respawn announcement.
  static constexpr std::chrono::seconds kRisesSoon{30};

  /// Ticks between AI updates of monsters far from all players. 1 s at 20 Hz.
  static constexpr uint64_t kFarTicks = 20;

  /// Copies of a land share content and paths.
  explicit World(
      uint32_t seed = std::mt19937::default_seed, Terrain terrain = Terrain(),
      std::shared_ptr<const Content> content = std::make_shared<Content>(),
      std::shared_ptr<Paths> paths = nullptr);

  /// Lands joined to one ground, on which Player::land follows the tile.
  World(uint32_t seed, Tiles tiles, std::shared_ptr<const Content> content,
        std::shared_ptr<Paths> paths = nullptr);
  World(const World&) = delete;
  World& operator=(const World&) = delete;

  /// The parts, with the rules and the data of trading, duels, quests and more.
  Trading& trading() { return trading_; }
  const Trading& trading() const { return trading_; }
  Dueling& dueling() { return dueling_; }
  const Dueling& dueling() const { return dueling_; }
  GuildWars& wars() { return wars_; }
  const GuildWars& wars() const { return wars_; }
  Bags& bags() { return bags_; }
  const Bags& bags() const { return bags_; }
  Professions& professions() { return professions_; }
  const Professions& professions() const { return professions_; }
  Seating& seating() { return seating_; }
  const Seating& seating() const { return seating_; }
  Townsfolk& townsfolk() { return townsfolk_; }
  const Townsfolk& townsfolk() const { return townsfolk_; }
  Quests& quests() { return quests_; }
  const Quests& quests() const { return quests_; }
  Battlefield& battlefield() { return battlefield_; }
  const Battlefield& battlefield() const { return battlefield_; }

  Delve& delve() { return delve_; }
  const Delve& delve() const { return delve_; }

  void Join(uint32_t id, Player player);

  /// After its monsters have spawned.
  void SetStages(const world::Land& land,
                 std::shared_ptr<const StageGrounds> grounds);

  void AddFire(Position at) { fires_.push_back(at); }

  /// `tile` is an index into the tiles of ground().
  void SetBlights(Blights blights, std::size_t tile = 0) {
    blights_.at(tile) = std::move(blights);
  }
  /// By tile.
  const std::vector<Blights>& blights() const { return blights_; }

  /// burn is damage per second. Overlapping fires keep the higher values.
  void Ignite(uint32_t id, Player& player, int burn,
              std::chrono::nanoseconds lasting);

  void Leave(uint32_t id);

  /// The attack is refused while swimming, once per press.
  void SetInput(uint32_t id, float x, float z, bool run, bool attack = false,
                float rise = 0.0f, uint32_t jumps = 0, bool jump = false,
                uint32_t dashes = 0, float dash_yaw = 0.0f, bool back = false);

  /// Holds a player in the air or in a dash for a tick without an input, which
  /// keeps the curve that their client predicted.
  void Wait(uint32_t id);

  bool InTheAir(uint32_t id) const;
  bool Dashing(uint32_t id) const;

  /// Sets the target of attacks and skills, 0 for none. A skill under way keeps
  /// its target, and the next one starts on this.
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

  /// A cinematic starts on the screen of the player, see Audience. It gives no
  /// shelter from a fight.
  absl::Status Watch(uint32_t id, uint32_t cinematic);
  void StopWatching(uint32_t id) { audience_.Leave(id); }

  absl::Status GiveItem(uint32_t id, std::string_view item, uint32_t count);

  absl::Status GiveGold(uint32_t id, uint32_t gold);

  absl::Status Teach(uint32_t id, std::string_view skill);

  void UseSkill(uint32_t id, uint32_t skill);

  static constexpr std::size_t kMostDesigns = 4;

  /// The name has to be 3 to 20 letters and spaces.
  absl::Status Design(uint32_t id, const protocol::Design& design);

  /// Returns the chat line for nearby players.
  absl::StatusOr<Sentence> Emote(uint32_t id, uint32_t emote);
  absl::Status Ride(uint32_t id);

  static constexpr uint32_t kMostRolled = 1'000'000;

  /// Uniform in [1, most]. Returns the chat line for nearby players.
  absl::StatusOr<Sentence> Roll(uint32_t id, uint32_t most);

  void SetGuild(uint32_t id, uint32_t guild);

  /// Within reach meters, on the same storey and without a wall between.
  bool Reaches(Position from, Position to, float reach) const {
    return scene_.Reaches(from, to, reach);
  }

  /// True in a duel, a guild war or between factions in Campus Martius.
  bool Hostile(uint32_t id, uint32_t other) const;

  /// By chance the monster is corrupted, and again each time it respawns.
  uint32_t Spawn(Monster monster);

  uint32_t Spawn(Npc npc) { return townsfolk_.Spawn(std::move(npc)); }

  void Step(std::chrono::nanoseconds time);

  std::vector<Notice> TakeNotices() { return scene_.TakeNotices(); }

  std::vector<Event> TakeEvents() { return scene_.TakeEvents(); }

  const IdMap<Player>& players() const { return scene_.players(); }
  const IdMap<Monster>& monsters() const { return monsters_; }

  /// nullptr on a battlefield.
  Paths* paths() { return paths_.get(); }

  const WorldGround& ground() const { return scene_.ground(); }
  /// Of a separate land. CHECK-fails for joined ones.
  const Terrain& terrain() const;

  void Build(Built built) { scene_.Build(std::move(built)); }
  const Built& built() const { return scene_.built(); }

  const Thinking& thinking() const { return thinking_; }

 private:
  /// Player::land of the tile that the player is on, in joined lands.
  void Settle(uint32_t id, Player& player);
  void Remember(Player& player) const;
  bool CanRide(const Player& player) const;
  void StepPlayers(std::chrono::nanoseconds time);
  void StepMonsters(std::chrono::nanoseconds time);
  /// The bosses, broods and turrets of a battlefield.
  void StepField(std::chrono::nanoseconds time);
  /// Removes adds once their boss resets or respawns.
  void DismissAdds();

  /// The tick of a player, in world_players.cc.
  ///
  /// ```
  ///  PassTime() -> Cast() -> PickSkill() -> TakeKeys() -> UseSkill() -> Move()
  ///                  |                                        |
  ///                  v                                        v
  ///          the skill goes on                  it starts, or the player runs
  ///                                             to its target
  /// ```
  void Act(uint32_t id, Player& player, std::chrono::nanoseconds time);
  /// Runs down the cooldowns, the boosts and the breath of a flying mount.
  void PassTime(uint32_t id, Player& player, std::chrono::nanoseconds time);
  /// Lands the blows that are due. Returns true once the skill is over.
  bool Cast(uint32_t id, Player& player, std::chrono::nanoseconds time);
  /// Sets input_skill to the next of the combo while the attack key is held,
  /// or to 0 if the player can't use the one they asked for.
  void PickSkill(uint32_t id, Player& player, bool on_foot);

  /// What the keys ask for in this tick.
  struct Moves {
    bool walks = false;
    bool jumps = false;
    /// A jump or a dash out of an emote that sits.
    bool stands_up = false;
    bool dashes = false;

    bool Any() const { return walks || jumps || stands_up || dashes; }
  };
  /// Uses up the presses that do something else than jump or dash.
  Moves TakeKeys(Player& player) const;
  static void EndEmote(Player& player, std::chrono::nanoseconds time);
  /// Starts input_skill, or runs to its target. Returns false without either.
  bool UseSkill(uint32_t id, Player& player, const Moves& moves,
                std::chrono::nanoseconds time);
  /// Whether the dash of a new press starts in the next Move().
  bool WantsDash(const Player& player) const;
  void Move(uint32_t id, Player& player, std::chrono::nanoseconds time);
  /// x and z are the direction, clamped to length 1. `back` faces against it,
  /// see Backs().
  void Go(uint32_t id, Player& player, float x, float z, bool run, bool back,
          std::chrono::nanoseconds time);
  /// Fills bodies_ and large_bodies_.
  void Gather();
  /// Who isn't walking moves aside for those who stood there before, and out of
  /// large monsters.
  void MakeRoom(uint32_t id, Player& player, std::chrono::nanoseconds time);
  /// Around the corrupted ground, which shuns it.
  std::vector<Position> WayTo(const Player& player, Position to,
                              Paths::Swims swims);
  /// Moves a dead swimmer with the current and up to the surface.
  void Drift(Player& player, std::chrono::nanoseconds time);

  /// Direction of a run there, around the scene's columns.
  Place Towards(const Player& player, Position to) const;
  void Approach(uint32_t id, Player& player, float reach,
                std::chrono::nanoseconds time);
  void Follow(uint32_t id, Player& player, std::deque<Position>& way,
              std::chrono::nanoseconds time);
  /// A dash that starts or goes on while the player walks to a place. It leads
  /// along the way there, which is found again from its end. One that reaches
  /// past the place cancels the walk.
  void DashOnTheWay(uint32_t id, Player& player, std::chrono::nanoseconds time);
  /// Runs along with a dash, as with its key held. `yaw` is for one that
  /// starts.
  void RunOn(uint32_t id, Player& player, float yaw,
             std::chrono::nanoseconds time);
  /// Where the target is, if its edge is within `reach` meters.
  std::optional<Position> Target(const Player& player, float reach) const;
  /// Meters from the target's middle to its edge, 0 without one.
  float TargetGirth(const Player& player) const;
  /// Lag-compensated position of the other player.
  Position Seen(const Player& player, uint32_t other) const;
  void Aim(Player& player, float reach);
  /// nullptr if the skill isn't known, is on cooldown or lacks a target.
  const skills::Skill* Usable(const Player& player, uint32_t id) const;
  void Start(Player& player, const skills::Skill& skill);
  static void TakePick(Player& player);

  struct Impact;
  /// Blow `index` of `blows`, which share the damage of the skill.
  void Land(uint32_t id, Player& player, const skills::Effect& effect,
            const skills::Blow& blow, int index, int blows);
  /// Whether a blow lands on the target alone, in front of the player, or all
  /// around its blast, and `other` is there.
  static bool TakesIn(const Impact& impact, uint32_t target, uint32_t other,
                      Position at);
  /// Whether a monster, a boss of the field or a tower can be hit, and is in
  /// reach.
  bool Open(const Impact& impact, const Monster& monster) const;
  bool Open(const Impact& impact, uint32_t unit, const Side& side,
            const Monster& boss) const;
  bool Open(const Impact& impact, const Side& side, const Tower& tower) const;
  /// Ids of all that are open, ascending.
  std::vector<uint32_t> InReach(const Impact& impact) const;
  RolledBlow RollFor(const Impact& impact, std::optional<int> dodge);
  void LandOnMonsters(const Impact& impact);
  void LandOnField(const Impact& impact);
  void LandOnPlayers(const Impact& impact);

  /// `before` is the time of the cast at the last tick.
  void Stride(Player& player, const skills::Effect& effect,
              std::chrono::nanoseconds before);
  void Burn(uint32_t id, Monster& monster, std::chrono::nanoseconds time);
  /// Rolled for each hit and monster.
  bool KnocksBack(const Impact& impact);
  void Push(Position from, Monster& monster, float metres);
  /// Returns true while the push lasts.
  bool Slide(Monster& monster, std::chrono::nanoseconds time);
  /// lift is in meters. Negative slams the monster down.
  static void Throw(Monster& monster, float lift);
  /// Returns true while airborne.
  static bool Fly(Monster& monster, std::chrono::nanoseconds time);
  void Hurt(uint32_t id, Player& player, uint32_t monster_id, Monster& monster,
            const RolledBlow& blow);
  /// Damages a field boss. No rewards or adds.
  void Wound(uint32_t id, Player& player, uint32_t unit, Monster& warden,
             Contest& contest, const RolledBlow& blow);
  void Wound(uint32_t id, Player& player, uint32_t unit, Tower& tower,
             Contest& contest, const RolledBlow& blow);
  void Credit(uint32_t id, const Player& player, uint32_t unit, uint32_t kind,
              Contest& contest, int taken, const RolledBlow& blow);
  /// Duels stop at 1 health, war damage can kill.
  void Hurt(uint32_t from, uint32_t id, Player& player, const RolledBlow& blow);
  void Reward(uint32_t id, Player& player, uint32_t monster_id,
              const Monster& monster);
  /// Players near the monster whom a faction fights.
  std::vector<uint32_t> RivalsBy(const Monster& monster,
                                 uint32_t faction) const;
  /// side is the monster's faction, or 0 for none.
  void Act(Monster& monster, const std::vector<uint32_t>& around,
           std::chrono::nanoseconds time, uint32_t side = 0);
  /// Separation steering between monsters that chase the same player.
  void Spread();
  /// The nearest place to `at` outside the bodies of monsters, or `at`.
  Position Beside(Position at) const;

  void Shift(Monster& monster, float dx, float dz);
  void CallAdds(uint32_t id, std::size_t phase);
  /// Opens the doors of a cleared stage, and calls what a wrong device wakes.
  void Explore();
  /// Gives the monsters to kill in this stage more health for more players.
  void Toughen();
  /// Rolls the corruption of a monster that spawns, at full health.
  void Corrupt(Monster& monster);
  void Announce(const Monster& boss,
                const std::function<Sentence(Part boss)>& news);
  /// The fall of a boss of a dungeon, which closes before the boss is back.
  void AnnounceLast(const Monster& boss, const Player* most, int helped);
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
  enum class Harm { kBlow, kFire, kCorruption };

  /// Bypasses armor. `monster` is the kind that deals a blow.
  void Suffer(uint32_t id, Player& player, int damage, Harm harm,
              uint32_t monster = 0);
  /// Empty for a kind that the content doesn't have.
  Sentence CauseOf(Harm harm, uint32_t monster) const;
  void Scorch(uint32_t id, Player& player, std::chrono::nanoseconds time);
  /// Takes a share of the health of a player on corrupted ground.
  void Sicken(uint32_t id, Player& player, std::chrono::nanoseconds time);
  /// Heals outside of a fight, without an event.
  void Recover(uint32_t id, Player& player, std::chrono::nanoseconds time);
  /// Hits players at their current position.
  void LandSkill(const Monster& monster, uint32_t side = 0);

  Scene scene_;
  Trading trading_{scene_};
  Dueling dueling_{scene_};
  GuildWars wars_;
  Bags bags_{scene_, trading_};
  Professions professions_{scene_, trading_};
  Seating seating_{scene_};
  Townsfolk townsfolk_{scene_};
  Quests quests_{scene_, townsfolk_};
  Audience audience_{scene_};
  Battlefield battlefield_{scene_};
  Delve delve_{scene_};

  std::vector<Position> fires_;
  std::vector<Blights> blights_;
  std::shared_ptr<Paths> paths_;
  IdMap<Monster> monsters_;
  /// Phase changes of this step. The adds spawn after the attacks.
  std::vector<std::pair<uint32_t, std::size_t>> calls_;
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
  /// The players on their feet, as of the start of the step.
  Bodies bodies_;
  /// The large monsters alive.
  std::vector<LargeBody> large_bodies_;
  /// Spreads the AI updates of far monsters over the ticks.
  uint64_t steps_ = 0;
  Thinking thinking_;
  Cells players_in_;
  Watched watched_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_WORLD_H_
