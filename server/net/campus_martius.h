#ifndef NANOMMO_SERVER_NET_CAMPUS_MARTIUS_H_
#define NANOMMO_SERVER_NET_CAMPUS_MARTIUS_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <string>

#include "common/content/campus.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "server/login/consul.h"
#include "server/net/clients.h"
#include "server/net/held_players.h"
#include "server/storage/battles.h"
#include "server/world/copies.h"
#include "server/world/world.h"

namespace nanommo {

/// Campus Martius, from both sides. The server there opens and closes the
/// battlefield, and a regular world sends the players there.
class CampusMartius {
 public:
  /// battles is nullptr in a regular world.
  CampusMartius(std::string world, Battles* battles, Copies& copies,
                Clients& clients, HeldPlayers& held);

  bool runs_here() const { return battles_ != nullptr; }

  /// Unix seconds, 0 while Campus Martius is closed.
  int64_t closes() const;

  /// Unix seconds, 0 while closed or without a lobby phase.
  int64_t fights() const;

  void SetListing(std::optional<CampusListing> listing);

  /// Instance that Campus Martius sends the players back to.
  void SetHome(std::optional<protocol::WorldListing> home);

  /// Puts an arriving player at the base of their faction. Returns the place
  /// they came from, or nullopt without a faction.
  std::optional<Return> PlaceAtBase(Player& player) const;

  /// Tells a player in a lobby when the fight starts.
  void Greet(uint32_t id);

  /// Enlist and march.
  void Act(uint32_t id, const protocol::Input& input);

  /// Opening hours come from the content, or from Redis if an admin opened it.
  void Step();

  void CountKill(uint32_t faction) { ++kills_[faction]; }

  /// Empty while closed.
  protocol::Battle Shown() const;

 private:
  void Enlist(uint32_t id, uint32_t npc);
  void March(uint32_t id, uint32_t npc);
  void ReadWindow();
  void StartFight();
  /// Moves all players to home_, or disconnects them without one.
  void SendHome();
  void TellEveryone(const Sentence& said);
  Sentence Closed() const;

  std::string world_;
  Battles* battles_;
  Copies& copies_;
  Clients& clients_;
  HeldPlayers& held_;
  std::optional<CampusListing> listing_;
  std::optional<protocol::WorldListing> home_;
  /// Empty while closed.
  std::optional<int64_t> closes_;
  /// Unix seconds, 0 without a lobby phase.
  int64_t fights_ = 0;
  /// Minutes in the last countdown announcement.
  int64_t told_ = 0;
  bool warned_ = false;
  std::chrono::steady_clock::time_point window_read_;
  /// Redis's last answer, kept while it's unreachable.
  Opening called_;
  /// By faction, since Campus Martius last opened.
  std::map<uint32_t, uint32_t> kills_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_CAMPUS_MARTIUS_H_
