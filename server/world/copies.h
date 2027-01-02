#ifndef NANOMMO_SERVER_WORLD_COPIES_H_
#define NANOMMO_SERVER_WORLD_COPIES_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string_view>
#include <vector>

#include "absl/status/status.h"

#include "common/content/content.h"
#include "common/terrain/coordinate.h"
#include "server/world/cells.h"
#include "server/world/delve.h"
#include "server/world/drops.h"
#include "server/world/scene.h"
#include "server/world/world.h"

namespace nanommo {

struct Copy {
  Copy(int index, const CopyGround& ground,
       std::shared_ptr<const Content> content);

  /// Whether a land, by the index into Lands(), is here.
  bool Has(int index) const;

  /// The land at a place in `world`.
  int LandAt(Position at) const;

  /// The first one here in a joined world.
  int land = 0;
  World world;
  Cells npc_cells;
  /// Id of the player who made a dungeon copy, 0 for an open land.
  uint32_t owner = 0;
  std::chrono::nanoseconds empty{0};
  /// Of a dungeon, until it closes. nullopt for a copy that stays open.
  std::optional<std::chrono::nanoseconds> left;
  /// Faction id for a lobby of Campus Martius, 0 for the battlefield.
  uint32_t lobby = 0;
};

/// The lands of one server. An open land has one shared copy, a dungeon one per
/// party, or per player without a party. Joined lands are in one copy, where
/// players walk from land to land without the way below. See JoinLands().
///
/// ```
///  GoThrough(id, to) --For(to, id, party)--> copy id, created if missing
///        |                               |
///        +--Carry(): from.Leave(id) --Player--> to.Join(id)
/// ```
///
/// A dungeon with an open_s closes that long after it was made. Close() carries
/// the players out, and the next step drops the copy.
///
/// Server::Move() moves players to another server.
class Copies {
 public:
  /// Lifetime of an empty dungeon copy.
  static constexpr std::chrono::minutes kEmptyLife{5};

  /// With battle, runs the battle lands. Without it, all the others.
  Copies(uint32_t seed, Content content, bool battle = false);

  /// Falls back to the first land here if the saved one isn't run here.
  void Join(uint32_t id, Player player);

  void Leave(uint32_t id);

  Copy* Of(uint32_t id);
  const Copy* Of(uint32_t id) const;

  /// Of the copy that the player is in, 0 without one.
  uint32_t IdOf(uint32_t id) const;

  /// The world the player is in, nullptr without one.
  World* WorldOf(uint32_t id);

  /// The player must be here.
  const Player& PlayerOf(uint32_t id) const;

  /// Ignores case. 0 if nobody here has that name.
  uint32_t PlayerNamed(std::string_view name) const;

  absl::Status Summon(uint32_t id, uint32_t to);

  /// Takes a player through the gate to the land with index `to`. Fails for the
  /// dead and out of the gate's reach. A dungeon is shared with `party`, the
  /// members' player ids.
  absl::Status GoThrough(uint32_t id, uint32_t to,
                         std::span<const uint32_t> party = {});

  /// Also drops expired dungeons.
  void Step(std::chrono::nanoseconds time);

  const std::map<uint32_t, Copy>& all() const { return copies_; }

  const Content& content() const { return *content_; }

  std::vector<Notice> TakeNotices();

  std::vector<Event> TakeEvents();

  /// By copy id.
  std::map<uint32_t, std::vector<DropChange>> TakeDropChanges();
  std::map<uint32_t, std::vector<HarvestChange>> TakeHarvestChanges();

  /// Tells the lands that the player's bag was saved, or never will be.
  void BagSaved(uint32_t id);
  void BagLost(uint32_t id);

  std::set<uint32_t> TakeTradeNews();

  std::set<uint32_t> TakeDuelNews();

  void SetWars(const std::vector<War>& wars);

  std::vector<WarKill> TakeWarKills();

  std::vector<BattleKill> TakeBattleKills();

  std::vector<Capture> TakeCaptures();

  std::vector<Razing> TakeRazings();

  /// Resets the battlefield. With lobby, the lobby phase comes first.
  void ResetField(bool lobby = false);

  /// Moves the players in the lobbies to their bases. Returns their ids.
  std::vector<uint32_t> Muster();
  std::map<uint32_t, uint32_t> Waiting() const;

  /// nullptr unless this server runs Campus Martius.
  const Field* field() const;

  int players() const;

  const Thinking& thinking() const { return thinking_; }

 private:
  /// Copy of a dungeon by priority: where a member of the party is, made by the
  /// player, made by a member, a new one.
  uint32_t For(int land, uint32_t id, std::span<const uint32_t> party = {});
  uint32_t Lobby(uint32_t faction);
  void Carry(uint32_t id, uint32_t to, Position at,
             std::optional<float> yaw = std::nullopt);
  /// Puts the players of a dungeon out at the gate.
  void Close(const Copy& copy);

  std::shared_ptr<const Content> content_;
  /// By land. A dungeon with stages has one more for each of them.
  std::vector<std::shared_ptr<const StageGrounds>> grounds_;
  std::map<uint32_t, Copy> copies_;
  uint32_t next_ = 1;
  std::map<uint32_t, uint32_t> where_;
  std::vector<War> wars_;
  bool battle_;
  Thinking thinking_;
  std::vector<Notice> notices_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_COPIES_H_
