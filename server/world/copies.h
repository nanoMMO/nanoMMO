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

struct Copy {
  int land = 0;
  World world;
  Cells npc_cells;
  /// The player whose copy of a dungeon it is, or 0 for an open land.
  uint32_t owner = 0;
  std::chrono::nanoseconds empty{0};
  /// In Campus Martius, the faction whose lobby it is, or 0 for the field.
  uint32_t lobby = 0;
};

/// An open land has one copy, and a dungeon one for each player who goes in.
class Copies {
 public:
  /// How long an empty dungeon waits for its player to come back.
  static constexpr std::chrono::minutes kEmptyLife{5};

  /// With battle they're the battle lands, and without it the rest.
  Copies(uint32_t seed, Content content, bool battle = false);

  /// One saved in a land that isn't run here starts in the first one that is.
  void Join(uint32_t id, Player player);

  void Leave(uint32_t id);

  Copy* Of(uint32_t id);

  absl::Status Summon(uint32_t id, uint32_t to);

  /// Goes through the gates too, and drops copies empty for kEmptyLife.
  void Step(std::chrono::nanoseconds time);

  const std::map<uint32_t, Copy>& all() const { return copies_; }

  const Content& content() const { return *content_; }

  std::vector<Notice> TakeNotices();

  std::vector<Event> TakeEvents();

  std::set<uint32_t> TakeTradeNews();

  std::set<uint32_t> TakeDuelNews();

  void SetWars(const std::vector<War>& wars);

  std::vector<WarKill> TakeWarKills();

  std::vector<BattleKill> TakeBattleKills();

  std::vector<Capture> TakeCaptures();

  std::vector<Razing> TakeRazings();

  /// As Campus Martius opens, with its lobbies first if there are to be some.
  void ResetField(bool lobby = false);

  /// From the lobbies to their bases. Returns whom it took.
  std::vector<uint32_t> Muster();
  std::map<uint32_t, uint32_t> Waiting() const;

  /// Campus Martius's, or nullptr where it isn't run.
  const Field* field() const;

  int players() const;

  const Thinking& thinking() const { return thinking_; }

 private:
  uint32_t For(int land, uint32_t id);
  uint32_t Lobby(uint32_t faction);
  void Carry(uint32_t id, uint32_t to, Position at);
  void Travel();

  std::shared_ptr<const Content> content_;
  std::vector<Terrain> terrains_;
  std::vector<std::shared_ptr<Paths>> paths_;
  std::map<uint32_t, Copy> copies_;
  uint32_t next_ = 1;
  std::map<uint32_t, uint32_t> where_;
  std::vector<War> wars_;
  bool battle_;
  Thinking thinking_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_COPIES_H_
