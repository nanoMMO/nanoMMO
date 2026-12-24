#ifndef NANOMMO_SERVER_NET_SERVER_H_
#define NANOMMO_SERVER_NET_SERVER_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "asio/io_context.hpp"
#include "asio/ip/tcp.hpp"
#include "asio/ip/udp.hpp"
#include "asio/ssl/context.hpp"
#include "asio/steady_timer.hpp"

#include "common/content/campus.h"
#include "common/content/content.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"
#include "server/login/consul.h"
#include "server/login/tokens.h"
#include "server/net/budget.h"
#include "server/net/drop_news.h"
#include "server/net/interest.h"
#include "server/net/remembered.h"
#include "server/net/serialized.h"
#include "server/net/session.h"
#include "server/net/token_bucket.h"
#include "server/storage/chat_log.h"
#include "server/storage/deliveries.h"
#include "server/storage/players.h"
#include "server/telemetry/events.h"
#include "server/telemetry/metrics.h"
#include "server/world/battles.h"
#include "server/world/copies.h"
#include "server/world/guilds.h"
#include "server/world/inputs.h"
#include "server/world/parties.h"
#include "server/world/storyteller.h"
#include "server/world/wars.h"
#include "server/world/weather.h"
#include "server/world/world.h"

namespace nanommo {

/// Position before entering Campus Martius, saved in place of the current one.
struct Return {
  int land = 0;
  Coordinate x;
  Coordinate z;
};

/// What is saved of a player. `back` replaces a place in Campus Martius.
Progress ProgressOf(const Player& player, const Return* back);

/// A world server. One thread runs the io_context with the sessions, the 20 Hz
/// tick and the calls to Redis and MySQL.
///
/// ```
///  client --Input, TCP--> Inputs::Take(), queued per player
///                                  |
///  Tick()                          v
///  +----------------------------------------------------------+
///  | ApplyInputs    one queued input per player               |
///  | ReadWars       MySQL, every 5 s                          |
///  | Copies::Step   World::Step() per copy                    |
///  | RecordEvents   XADD events ------------> Redis, recorder |
///  | SaveChanged    HSET player:<world>:<id> -> Redis, saver  |
///  | RenewLeases    EVAL, every 1 s --------> Redis           |
///  | Broadcast      snapshots, UDP ---------> clients         |
///  | ShowEvents     World.events, TCP ------> clients         |
///  | SendChat, SendBags, SendQuests... TCP -> clients         |
///  +----------------------------------------------------------+
/// ```
///
/// Stories, Consul and deliveries run on other threads, and post their results
/// back to the io_context.
class Server {
 public:
  /// With battles the server runs Campus Martius, with nullptr a regular world.
  static absl::StatusOr<std::unique_ptr<Server>> Create(
      asio::io_context& io, uint16_t port, asio::ssl::context& tls,
      std::chrono::nanoseconds interval, std::string name, uint32_t seed,
      const Content& content, Metrics& metrics, Tokens& tokens,
      Players& players, Guilds& guilds, Events& events,
      Storyteller& storyteller, Battles* battles = nullptr);

  int players() const;

  /// Unix seconds, 0 while Campus Martius is closed.
  int64_t closes() const;

  /// Unix seconds, 0 while closed or without a lobby phase.
  int64_t fights() const;

  void SetCampus(std::optional<CampusListing> campus);

  /// Instance that Campus Martius sends its players back to.
  void SetHome(std::optional<protocol::WorldListing> home);

  /// Character names.
  void SetGameMasters(std::set<std::string> names);

  /// Adds players to the leader's party at login.
  void SetLiveParty(std::string leader);

  void SetCaller(Battles* caller);

  void SetDeliveries(Deliveries* deliveries);

  void SetChatLog(ChatLog* log);

  /// Moves all players to the next instance of this world and stops ticking.
  /// Returns the number of players moved.
  ///
  /// ```
  ///  this instance          Redis            client        next instance
  ///    |--HSET player:*------>|                 |                |
  ///    |--SET token:<hex>---->|                 |                |
  ///    |--EVAL kPass--------->| playing:* names next instance    |
  ///    |--World{move{host, port, token}}------->|                |
  ///    |                      |                 |--Hello{token}->|
  ///    |                      |<--GETDEL token:<hex>-------------|
  ///    |                      |<--EVAL kTake, HMGET player:*-----|
  /// ```
  int HandOver(const std::string& host, uint16_t port);

  /// Port of both TCP and UDP. Chosen by the system if Create got 0.
  uint16_t port() const;

 private:
  Server(asio::io_context& io, asio::ssl::context& tls,
         std::chrono::nanoseconds interval, std::string name, uint32_t seed,
         const Content& content, Metrics& metrics, Tokens& tokens,
         Players& players, Guilds& guilds, Events& events,
         Storyteller& storyteller, Battles* battles);

  absl::Status Start(uint16_t port);
  World* WorldOf(uint32_t id);
  void Accept();
  uint32_t HandleHello(Session& session, const std::string& bytes);
  void Leave(uint32_t id);
  /// mark attaches the player's position to the line.
  void Say(uint32_t id, const std::string& text, const items::Stack& link,
           bool mark);
  void Whisper(uint32_t id, const protocol::Whisper& whisper,
               const items::Stack& link, bool mark);
  void SayNearby(uint32_t id, const std::string& text, const items::Stack& link,
                 bool mark);
  void Mark(uint32_t id, protocol::Chat& line);
  /// Resolves an item link. Empty without one, nullopt if the player doesn't
  /// hold the item.
  std::optional<items::Stack> Linked(uint32_t id, const items::Stack& link);
  void Emote(uint32_t id, uint32_t emote);
  void Roll(uint32_t id, uint32_t most);
  /// Serialized once for all players in range, the sender included.
  void SendNearby(uint32_t id, const protocol::World& told);
  void Talk(uint32_t id, const protocol::Talk& talk);
  void Learn(uint32_t id, const protocol::Learn& learn);
  void Buy(uint32_t id, const protocol::Buy& buy);
  void TakeQuest(uint32_t id, const protocol::Quest& quest);
  void Hear(uint32_t id, const protocol::Quest& quest);
  void TurnIn(uint32_t id, const protocol::Quest& quest);
  void GiveUp(uint32_t id, uint32_t quest);
  bool GameMaster(uint32_t id);
  void Teleport(uint32_t id, const protocol::Position& to);
  void Summon(uint32_t id, const protocol::Summon& summon);
  void SideWith(uint32_t id, const protocol::Side& side);
  void Vanish(uint32_t id);
  void Shield(uint32_t id);
  /// Game master command. minutes of 0 takes the duration from the content.
  void CallBattle(uint32_t id, uint32_t minutes,
                  std::optional<uint32_t> lobby = std::nullopt);
  void SetTime(uint32_t id, const protocol::SetTime& time);
  void SetWeather(uint32_t id, const protocol::SetWeather& weather);
  void GiveItem(uint32_t id, const protocol::Give& give);
  void GiveGold(uint32_t id, uint32_t gold);
  void Teach(uint32_t id, const std::string& skill);
  uint32_t PlayerNamed(std::string_view name) const;
  void KickOut(uint32_t id, const std::string& name);
  void Mute(uint32_t id, const protocol::Mute& mute);
  bool Muted(uint32_t id);
  void Ban(uint32_t id, const std::string& name, bool banned);
  void Report(uint32_t id, const protocol::Report& report);
  void Enlist(uint32_t id, uint32_t npc);
  void March(uint32_t id, uint32_t npc);
  /// Saves the players, passes their leases on and tells the clients to
  /// reconnect. Returns the number moved.
  int Move(const std::vector<uint32_t>& ids, const std::string& host,
           uint16_t port);
  /// Moves all players to home_, or disconnects them without one.
  void SendHome();
  const Return* ReturnOf(uint32_t id) const;
  void TellEveryone(const Sentence& said);
  Sentence Closed() const;
  void Item(uint32_t id, const protocol::ItemAction& action);
  void Trade(uint32_t id, const protocol::TradeAction& action);
  void Duel(uint32_t id, const protocol::DuelAction& action);
  void Craft(uint32_t id, const protocol::CraftAction& action);
  void Fish(uint32_t id, const protocol::FishAction& action);
  void Guild(uint32_t id, const protocol::GuildAction& action,
             const items::Stack& link, bool mark);
  void Found(uint32_t id, const std::string& name);
  void Ask(uint32_t id, const std::string& name);
  void Join(uint32_t id);
  void QuitGuild(uint32_t id);
  void SetRank(uint32_t id, uint32_t player, protocol::Rank rank);
  void Kick(uint32_t id, uint32_t player);
  void Disband(uint32_t id);
  void AskToWar(uint32_t id, const std::string& name);
  void ReadWars();
  void TellKills(const std::vector<WarKill>& kills);
  /// Opening hours come from the content, or from Redis if an admin opened it.
  void ReadWindow();
  void StartFight();
  void Claim(std::set<uint32_t> ids);
  void Deliver(const Delivery& delivery);
  const War* WarOf(uint32_t guild) const;
  void GuildSay(uint32_t id, const std::string& text, const items::Stack& link,
                bool mark);
  void GuildOnline(uint32_t id, bool online);
  void SendEarlier(uint32_t id);
  void TellGuild(uint32_t guild, const Sentence& news,
                 protocol::Channel channel = protocol::CHANNEL_WORLD);
  void RefreshGuild(uint32_t guild);
  /// MySQL errors read "try again", other refusals are sent as they are.
  void Refuse(uint32_t id, const absl::Status& why);
  void Refuse(uint32_t id, const Sentence& why,
              protocol::Channel channel = protocol::CHANNEL_WORLD);
  void Notify(uint32_t id, const Sentence& said,
              protocol::Channel channel = protocol::CHANNEL_WORLD);
  void Notify(uint32_t id, const protocol::Message& message,
              protocol::Channel channel = protocol::CHANNEL_WORLD,
              bool refused = false);
  void Receive();
  /// Applies one queued input per player.
  void ApplyInputs();
  void Tick();
  void SaveChanged(const std::vector<WarKill>& kills = {});
  void RenewLeases();
  /// One transaction. If a lease is lost, saves none and returns those players.
  absl::StatusOr<std::set<uint32_t>> Save(
      const std::vector<uint32_t>& ids,
      const std::optional<Traded>& traded = std::nullopt,
      const std::vector<WarKill>& kills = {});
  /// Closes the session without saving. kind is the metric label.
  void Drop(uint32_t id, const char* kind, std::string_view why);
  void RecordEvents(const std::vector<Event>& happened);
  /// After Broadcast, so TCP clients know the units an event refers to.
  void ShowEvents(const std::vector<Event>& happened);
  void Broadcast();
  /// Returns the time spent on delta compression.
  std::chrono::nanoseconds BroadcastCopy(uint32_t copy_id, const Copy& copy,
                                         bool full,
                                         const protocol::Battle& battle,
                                         Tally& tally);
  /// Delta snapshot for one client, up to kBudget.
  Chosen Delta(uint32_t id, uint32_t copy_id,
               std::span<const Serialized* const> units, const Player& player,
               Origin origin, int64_t sent, Tally& tally);
  void SendChat();
  void SendBags();
  void SendQuests();
  void SendDrops();
  void SendGuilds();
  void SendTrades();
  void SendDuels();
  void ActInParty(uint32_t id, const protocol::PartyAction& action);
  void InviteToParty(uint32_t id, const std::string& name);
  void JoinLiveParty(uint32_t id, const std::string& name);
  void LeaveParty(uint32_t id);
  void SendParties();
  std::vector<protocol::GuildMember> Roster(uint32_t guild);
  void SendTo(const asio::ip::udp::endpoint& client,
              std::shared_ptr<const std::string> part, std::string own);

  asio::ip::tcp::acceptor acceptor_;
  asio::ssl::context& tls_;
  asio::ip::udp::socket udp_;
  std::array<char, 1024> datagram_;
  asio::ip::udp::endpoint sender_;
  asio::steady_timer timer_;
  std::chrono::nanoseconds interval_;
  std::string name_;
  /// Name of this instance in Consul and in the leases.
  std::string instance_;
  uint32_t seed_;
  Copies copies_;
  Metrics& metrics_;
  Tokens& tokens_;
  Players& players_;
  Guilds& guilds_;
  Events& events_;
  Storyteller& storyteller_;
  /// nullptr for a regular world. closes_ is empty while closed.
  Battles* battles_;
  std::optional<int64_t> closes_;
  /// Unix seconds, 0 without a lobby phase.
  int64_t fights_ = 0;
  /// Minutes in the last countdown announcement.
  int64_t told_ = 0;
  std::chrono::steady_clock::time_point window_read_;
  /// Redis's last answer, kept while it's unreachable.
  Opening called_;
  bool warned_ = false;
  std::optional<protocol::WorldListing> home_;
  std::set<std::string> game_masters_;
  /// Runs /battle in a regular world. nullptr if there is no Campus Martius.
  Battles* caller_ = nullptr;
  /// Game master overrides by land index.
  std::map<int, SkyOverride> skies_;
  std::map<uint32_t, Return> returns_;
  /// By faction, since Campus Martius last opened.
  std::map<uint32_t, uint32_t> kills_;
  std::optional<CampusListing> campus_;
  std::map<uint32_t, std::shared_ptr<Session>> sessions_;
  std::map<std::string, uint32_t> udp_tokens_;
  std::map<uint32_t, asio::ip::udp::endpoint> udp_clients_;
  std::map<uint32_t, Progress> saved_;
  std::map<uint32_t, std::string> leases_;
  std::chrono::steady_clock::time_point renewed_;
  int broadcasts_ = 0;
  Views views_;
  Cells field_cells_;
  bool handing_over_ = false;
  protocol::World chat_;
  struct Limits {
    TokenBucket chat;
    TokenBucket story;
    TokenBucket item;
    TokenBucket guild;
    TokenBucket duel;
    TokenBucket craft;
    TokenBucket report;
  };
  std::map<uint32_t, Limits> limits_;
  /// By player id. Kept across logins until the server stops.
  std::map<uint32_t, std::chrono::steady_clock::time_point> mutes_;
  std::map<uint32_t, Membership> members_;
  std::set<uint32_t> guild_news_;
  Parties parties_;
  std::string live_party_;
  uint32_t live_party_id_ = 0;
  /// Last message sent by party id, to skip unchanged parties.
  std::set<uint32_t> party_news_;
  std::map<uint32_t, std::string> sent_parties_;
  int party_ticks_ = 0;
  std::vector<War> wars_;
  std::chrono::steady_clock::time_point wars_read_;
  Scoring scoring_;
  Deliveries* deliveries_ = nullptr;
  ChatLog* chat_log_ = nullptr;
  std::chrono::steady_clock::time_point claimed_;
  std::set<uint32_t> waiting_;
  Inputs inputs_;
  /// Ack state per client for delta compression.
  std::map<uint32_t, Remembered> remembered_;
  /// Clients that accept delta snapshots (Hello.changes).
  std::set<uint32_t> take_changes_;
  /// Clients whose Hello set drops. The others get World.ground.
  std::set<uint32_t> take_drops_;
  std::map<uint32_t, std::optional<DropsTold>> told_drops_;
  /// Last revision sent by player id.
  std::map<uint32_t, uint32_t> sent_bags_;
  std::map<uint32_t, uint32_t> sent_quests_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_SERVER_H_
