#ifndef NANOMMO_SERVER_NET_GUILD_SERVICE_H_
#define NANOMMO_SERVER_NET_GUILD_SERVICE_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "absl/status/statusor.h"

#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "server/net/clients.h"
#include "server/net/held_players.h"
#include "server/storage/guilds.h"
#include "server/storage/storage_thread.h"
#include "server/world/copies.h"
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
               Clients& clients, HeldPlayers& held);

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

  /// Each tick, and reads MySQL at five-second intervals.
  void ReadWars();

  /// Hands over the gold out of the banks to the players `here`, and forgets
  /// the bank moves that MySQL has. Each tick, and reads MySQL once a second
  /// while there are moves to settle, else every ten.
  ///
  /// ```
  ///  Withdraw() --> guild_gold, settled_at NULL --> Guilds::News()
  ///                      ^                              |
  ///                      | the saver settles it         v
  ///                      +-- with the bag <-- Bags::PayOut(), once per id
  /// ```
  void SettleGold(const std::vector<uint32_t>& here);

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
  void Create(uint32_t id, const std::string& name);
  void Founded(const Actor& actor, const Membership& founded);
  void Joined(const Actor& actor, const Membership& joined);
  void Quit(const Actor& actor, const Left& left);
  void PutInBank(uint32_t id, uint32_t gold);
  void Withdraw(uint32_t id, uint32_t gold);
  void TakeNews(const BankNews& news);
  void Promoted(uint32_t player, protocol::Rank rank, const Changed& changed);
  void Kicked(const Actor& actor, uint32_t player, const Changed& kicked);
  void Disbanded(const Actor& actor, const Left& ended);
  void Challenged(const Actor& actor, const War& war);
  void TakeWars(std::vector<War> read);

  /// Once the kills of a war that ended are counted.
  void ShowResults();

  /// As read from MySQL.
  struct Read {
    std::vector<protocol::GuildMember> roster;
    Bank bank;
    std::optional<War> last_war;
  };
  using Rosters = std::map<uint32_t, Read>;

  /// An empty Guild tells the client that the player has none.
  void Show(uint32_t id, const Rosters& rosters);

  /// With the deposits that are on their way to it.
  protocol::GuildBank Shown(uint32_t guild, const Bank& bank) const;

  /// No effect if the player has left.
  void SetGuild(uint32_t id, uint32_t guild);
  void Refresh(uint32_t guild);
  const War* WarOf(uint32_t guild) const;

  std::string world_;
  StorageThread& storage_;
  Copies& copies_;
  Clients& clients_;
  HeldPlayers& held_;
  std::map<uint32_t, Membership> members_;
  std::set<uint32_t> news_;
  std::vector<War> wars_;
  std::chrono::steady_clock::time_point wars_read_;
  /// When all kills of its last war are counted, by guild.
  std::map<uint32_t, std::chrono::steady_clock::time_point> counted_at_;
  /// While the storage thread reads them, one read at a time.
  bool reading_wars_ = false;
  bool reading_rosters_ = false;
  bool reading_gold_ = false;
  std::chrono::steady_clock::time_point gold_read_;
  /// Read again at the next tick.
  bool gold_waits_ = false;
  /// Those here since the read of the gold began. Who has left and come back
  /// may have had a payout elsewhere that the read shows as waiting.
  std::set<uint32_t> here_;
  /// Payouts whose player was told that they can't carry them.
  std::set<uint64_t> told_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_GUILD_SERVICE_H_
