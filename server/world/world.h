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
#include "server/world/bags.h"
#include "server/world/battlefield.h"
#include "server/world/blights.h"
#include "server/world/dueling.h"
#include "server/world/guild_wars.h"
#include "server/world/history.h"
#include "server/world/id_map.h"
#include "server/world/professions.h"
#include "server/world/quests.h"
#include "server/world/scene.h"
#include "server/world/townsfolk.h"
#include "server/world/trading.h"
#include "server/world/units.h"

namespace nanommo {

struct Contest;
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
///    +-- Professions   crafting and fishing
///    +-- Townsfolk     NPCs, lessons, wares       <-- Quests
///    +-- Quests        taken, counted, turned in
///    +-- Battlefield   standards and towers of Campus Martius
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
  Townsfolk& townsfolk() { return townsfolk_; }
  const Townsfolk& townsfolk() const { return townsfolk_; }
  Quests& quests() { return quests_; }
  const Quests& quests() const { return quests_; }
  Battlefield& battlefield() { return battlefield_; }
  const Battlefield& battlefield() const { return battlefield_; }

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

  const Terrain& terrain() const { return scene_.terrain(); }

  void Build(Built built) { scene_.Build(std::move(built)); }

  const Thinking& thinking() const { return thinking_; }

 private:
  bool CanRide(const Player& player) const;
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
  /// Duels stop at 1 health, war damage can kill.
  void Hurt(uint32_t from, uint32_t id, Player& player, int damage);
  void Reward(uint32_t id, Player& player, uint32_t monster_id,
              const Monster& monster);
  /// side is the monster's faction, or 0 for none.
  void Act(Monster& monster, const std::vector<uint32_t>& around,
           std::chrono::nanoseconds time, uint32_t side = 0);
  /// Separation steering between monsters that chase the same player.
  void Spread();
  /// The nearest place to `at` outside the bodies of monsters, or `at`.
  Position Beside(Position at) const;

  void Shift(Monster& monster, float dx, float dz);
  void CallAdds(uint32_t id, std::size_t phase);
  /// Rolls the corruption of a monster that spawns, at full health.
  void Corrupt(Monster& monster);
  void Announce(const Monster& boss,
                const std::function<Sentence(Part boss)>& news);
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

  Scene scene_;
  Trading trading_{scene_};
  Dueling dueling_{scene_};
  GuildWars wars_;
  Bags bags_{scene_, trading_};
  Professions professions_{scene_, trading_};
  Townsfolk townsfolk_{scene_};
  Quests quests_{scene_, townsfolk_};
  Battlefield battlefield_{scene_};

  std::vector<Position> fires_;
  Blights blights_;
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
  /// Spreads the AI updates of far monsters over the ticks.
  uint64_t steps_ = 0;
  Thinking thinking_;
  Cells players_in_;
  Watched watched_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_WORLD_H_
