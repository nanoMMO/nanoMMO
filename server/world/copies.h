#ifndef NANOMMO_SERVER_WORLD_COPIES_H_
#define NANOMMO_SERVER_WORLD_COPIES_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <vector>

#include "absl/status/status.h"

#include "common/content/content.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"
#include "server/net/interest.h"
#include "server/world/world.h"

namespace nanommo {

/// A land, running: a World of it, with its NPCs in their cells.
struct Copy {
  /// By its place in Lands().
  int land = 0;
  World world;
  Cells npc_cells;
  /// Whose copy of a dungeon it is, by their id. Nobody owns an open land's
  /// copy, which everyone in the world shares.
  uint32_t owner = 0;
  /// How long it's had nobody in it.
  std::chrono::nanoseconds empty{0};
  /// In Campus Martius, the faction whose lobby it is, or 0 for the field.
  uint32_t lobby = 0;
};

/// The world's lands, as copies. Each open land has one from the start, and a
/// dungeon has one for each player who goes in, from when they do. A world's
/// process runs all but its battle land, which its Campus Martius runs alone.
class Copies {
 public:
  /// After its last player leaves, a dungeon's copy stops, and waits this long
  /// for them before it goes, so that someone who steps out finds it as they
  /// left it.
  static constexpr std::chrono::minutes kEmptyLife{5};

  /// The world's seed makes each land's terrain, and the content fills them.
  /// With battle, they're the battle lands, and without, the rest.
  Copies(uint32_t seed, Content content, bool battle = false);

  /// Into their land's copy: the open land's, or for a dungeon, their own. One
  /// saved in a land these copies don't run, which nothing should save, starts
  /// in the middle of the first land they do.
  void Join(uint32_t id, Player player);

  void Leave(uint32_t id);

  /// The copy the player's in, or nullptr.
  Copy* Of(uint32_t id);

  absl::Status Summon(uint32_t id, uint32_t to);

  /// Steps the copies with players in them, and the open lands' always, takes
  /// players through the gates, and drops the dungeons' copies that have been
  /// empty for kEmptyLife.
  void Step(std::chrono::nanoseconds time);

  /// By their ids.
  const std::map<uint32_t, Copy>& all() const { return copies_; }

  /// What all of them are made of, which doesn't change as the game runs.
  const Content& content() const { return *content_; }

  /// The lines each copy has for its players since the last time.
  std::vector<Notice> TakeNotices();

  /// What's happened in all of them since the last time, each with the copy
  /// it happened in.
  std::vector<Event> TakeEvents();

  /// The players whose trade, in any of them, has opened, changed or ended
  /// since the last time.
  std::set<uint32_t> TakeTradeNews();

  /// The players whose duel, in any of them, has been asked for, counted
  /// down, started or ended since the last time.
  std::set<uint32_t> TakeDuelNews();

  /// The wars between the world's guilds, for each of them, and each made
  /// after.
  void SetWars(const std::vector<War>& wars);

  /// The players killed by an enemy at war, in any of them, since the last
  /// time.
  std::vector<WarKill> TakeWarKills();

  /// The players killed by a rival, in any of them, since the last time.
  std::vector<BattleKill> TakeBattleKills();

  /// The standards taken in Campus Martius since the last time.
  std::vector<Capture> TakeCaptures();

  /// The towers taken in Campus Martius since the last time.
  std::vector<Razing> TakeRazings();

  /// Campus Martius's field as it is when it opens, in the battle land's
  /// copy, with a warden at each standard and none held, in its lobby phase
  /// for an opening with lobbies, and in its fight for one without.
  void ResetField(bool lobby = false);

  /// Takes the players in the lobbies to the field, each at their faction's
  /// base, and starts the fight. Returns whom it took.
  std::vector<uint32_t> Muster();
  /// How many players wait in each faction's lobby, by the faction's id.
  std::map<uint32_t, uint32_t> Waiting() const;

  /// Campus Martius's field, in the battle land's copy, with who holds each
  /// standard, the towers standing and the score, or nullptr where it isn't
  /// run.
  const Field* field() const;

  /// In all the copies.
  int players() const;

  /// What the monsters in the copies it stepped cost, in the last step, and
  /// Campus Martius's field.
  const Thinking& thinking() const { return thinking_; }

 private:
  /// The copy of the land for the player, which for a dungeon it makes if
  /// they haven't one.
  uint32_t For(int land, uint32_t id);
  /// The copy of the battle land holding the faction's lobby, which it makes,
  /// with the campus file's room at its middle, if there's none yet.
  uint32_t Lobby(uint32_t faction);
  void Carry(uint32_t id, uint32_t to, Position at);
  void Travel();

  /// One copy, which each copy of each land shares.
  std::shared_ptr<const Content> content_;
  /// Each land's, made once, which each of its copies copies.
  std::vector<Terrain> terrains_;
  /// Each land's, which its copies share.
  std::vector<std::shared_ptr<Paths>> paths_;
  std::map<uint32_t, Copy> copies_;
  uint32_t next_ = 1;
  /// The copy each player's in, by their ids.
  std::map<uint32_t, uint32_t> where_;
  std::vector<War> wars_;
  bool battle_;
  Thinking thinking_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_COPIES_H_
