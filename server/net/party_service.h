#ifndef NANOMMO_SERVER_NET_PARTY_SERVICE_H_
#define NANOMMO_SERVER_NET_PARTY_SERVICE_H_

#include <cstdint>
#include <map>
#include <set>
#include <span>
#include <string>
#include <utility>

#include "common/protocol/nanommo.pb.h"
#include "server/net/clients.h"
#include "server/net/guild_service.h"
#include "server/world/copies.h"
#include "server/world/parties.h"

namespace nanommo {

/// Party actions, and the party frames sent to the members.
class PartyService {
 public:
  PartyService(std::string world, Copies& copies, Clients& clients,
               const GuildService& guilds);

  /// Adds players to the leader's party at login.
  void SetLiveParty(std::string leader) { live_leader_ = std::move(leader); }

  void JoinLiveParty(uint32_t id, const std::string& name, bool game_master);

  void Act(uint32_t id, const protocol::PartyAction& action);

  void Leave(uint32_t id);

  void SendNews();

  /// The members of the player's party, empty without one.
  std::span<const uint32_t> MembersWith(uint32_t id) const;

 private:
  void Invite(uint32_t id, const std::string& name);
  void Accept(uint32_t id);
  void Decline(uint32_t id);
  void Quit(uint32_t id);
  /// Puts players who share a dungeon in one party until that copy is gone.
  void ShareDungeons();
  /// Puts the members of each guild at war in one party until the war is over.
  void MusterGuilds();

  std::string world_;
  Copies& copies_;
  Clients& clients_;
  const GuildService& guilds_;
  Parties parties_;
  std::string live_leader_;
  uint32_t live_party_ = 0;
  std::set<uint32_t> news_;
  /// Last message sent by party id, to skip unchanged parties.
  std::map<uint32_t, std::string> sent_;
  /// Where players in a party were in this second, by their id.
  std::map<uint32_t, protocol::Mark> places_;
  int ticks_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_PARTY_SERVICE_H_
