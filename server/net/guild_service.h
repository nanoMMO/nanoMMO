#ifndef NANOMMO_SERVER_NET_GUILD_SERVICE_H_
#define NANOMMO_SERVER_NET_GUILD_SERVICE_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "server/net/clients.h"
#include "server/world/copies.h"
#include "server/world/guilds.h"
#include "server/world/wars.h"

namespace nanommo {

/// Guild actions, membership and wars of the players here. Guilds has the
/// copy in MySQL.
class GuildService {
 public:
  GuildService(std::string world, Guilds& guilds, Copies& copies,
               Clients& clients);

  /// Always from MySQL, since other instances change guilds too.
  void Load(uint32_t id);

  void Leave(uint32_t id);

  /// Tells the rest of the guild.
  void Announce(uint32_t id, bool online);

  /// All but CHANNEL_GUILD chat, which is in ChatService.
  void Act(uint32_t id, const protocol::GuildAction& action);

  /// nullptr without a guild.
  const Membership* Of(uint32_t id) const;

  void Tell(uint32_t guild, const Sentence& news,
            protocol::Channel channel = protocol::CHANNEL_WORLD);

  void Send(uint32_t guild, const protocol::World& message);

  void TellKills(const std::vector<WarKill>& kills);

  void ReadWars();

  /// Sends the guild window to the players whose guild changed.
  void SendNews();

 private:
  void Found(uint32_t id, const std::string& name);
  void Ask(uint32_t id, const std::string& name);
  void Join(uint32_t id);
  void Quit(uint32_t id);
  void SetRank(uint32_t id, uint32_t player, protocol::Rank rank);
  void Kick(uint32_t id, uint32_t player);
  void Disband(uint32_t id);
  void AskToWar(uint32_t id, const std::string& name);
  void Refresh(uint32_t guild);
  const War* WarOf(uint32_t guild) const;
  std::vector<protocol::GuildMember> Roster(uint32_t guild);

  std::string world_;
  Guilds& guilds_;
  Copies& copies_;
  Clients& clients_;
  std::map<uint32_t, Membership> members_;
  std::set<uint32_t> news_;
  std::vector<War> wars_;
  std::chrono::steady_clock::time_point wars_read_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_GUILD_SERVICE_H_
