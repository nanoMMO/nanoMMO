#ifndef NANOMMO_SERVER_NET_GUILD_SERVICE_H_
#define NANOMMO_SERVER_NET_GUILD_SERVICE_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "absl/status/statusor.h"

#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "server/net/clients.h"
#include "server/storage/storage_thread.h"
#include "server/world/copies.h"
#include "server/world/guilds.h"
#include "server/world/wars.h"

namespace nanommo {

/// Guild actions, membership and wars of the players here. MySQL has the
/// original, since other instances change guilds too.
///
/// ```
///  Act() --> Guilds::Create(), Kick()... on the storage thread
///                    |
///                    +-- refused --> Clients::Refuse
///                    +-- done -----> members_, World::SetGuild, Tell
///                                       |
///  SendNews() <-- the players changed --+
///      +--> Guilds::Roster() on the storage thread --> World{guild}
/// ```
class GuildService {
 public:
  GuildService(std::string world, StorageThread& storage, Copies& copies,
               Clients& clients);

  /// At login. NotFound for a player without a guild.
  void Add(uint32_t id, const absl::StatusOr<Membership>& membership);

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
  /// Who asked for a change. They may have left by the time MySQL answers.
  struct Actor {
    uint32_t id = 0;
    std::string name;
  };

  /// Runs change(Guilds&) on the storage thread. If it succeeds, calls
  /// done(actor, result), and otherwise tells the player why it didn't.
  template <typename Change, typename Done>
  void Run(uint32_t id, Change change, Done done);

  void Ask(uint32_t id, const std::string& name);
  void Founded(const Actor& actor, const Membership& founded);
  void Joined(const Actor& actor, const Membership& joined);
  void Quit(const Actor& actor, const Left& left);
  void Promoted(uint32_t player, protocol::Rank rank, const Changed& changed);
  void Kicked(const Actor& actor, uint32_t player, const Changed& kicked);
  void Disbanded(const Actor& actor, const Membership& ended);
  void Challenged(const Actor& actor, const War& war);
  void TakeWars(std::vector<War> read);

  using Rosters = std::map<uint32_t, std::vector<protocol::GuildMember>>;

  /// An empty Guild tells the client that the player has none.
  void Show(uint32_t id, const Rosters& rosters);

  /// No effect if the player has left.
  void SetGuild(uint32_t id, uint32_t guild);
  void Refresh(uint32_t guild);
  const War* WarOf(uint32_t guild) const;

  std::string world_;
  StorageThread& storage_;
  Copies& copies_;
  Clients& clients_;
  std::map<uint32_t, Membership> members_;
  std::set<uint32_t> news_;
  std::vector<War> wars_;
  std::chrono::steady_clock::time_point wars_read_;
  /// While the storage thread reads them, one read at a time.
  bool reading_wars_ = false;
  bool reading_rosters_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_GUILD_SERVICE_H_
