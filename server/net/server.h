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

#include "common/content/content.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"
#include "server/login/consul.h"
#include "server/login/tokens.h"
#include "server/net/budget.h"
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

/// Where a player was before Campus Martius, which is where they're saved.
struct Return {
  int land = 0;
  Coordinate x;
  Coordinate z;
};

class Server {
 public:
  /// Battles make it Campus Martius, or a world when it's nullptr.
  static absl::StatusOr<std::unique_ptr<Server>> Create(
      asio::io_context& io, uint16_t port, asio::ssl::context& tls,
      std::chrono::nanoseconds interval, std::string name, uint32_t seed,
      const Content& content, Metrics& metrics, Tokens& tokens,
      Players& players, Guilds& guilds, Events& events,
      Storyteller& storyteller, Battles* battles = nullptr);

  int players() const;

  /// In seconds since the epoch, or 0 while its Campus Martius is closed.
  int64_t closes() const;

  /// In seconds since the epoch, or 0 without lobbies or while it's closed.
  int64_t fights() const;

  void SetCampus(std::optional<CampusListing> campus);

  /// For Campus Martius, the instance its players go back to as it closes.
  void SetHome(std::optional<protocol::WorldListing> home);

  /// By the characters' names.
  void SetGameMasters(std::set<std::string> names);

  /// Puts players into the leader's party as they log in, as on the stream.
  void SetLiveParty(std::string leader);

  void SetCaller(Battles* caller);

  void SetDeliveries(Deliveries* deliveries);

  void SetChatLog(ChatLog* log);

  /// Saves the players, sends them to the next instance and stops ticking.
  /// Returns how many it told.
  int HandOver(const std::string& host, uint16_t port);

  /// The port of both TCP and UDP, which the system picks if Create got 0.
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
  /// With mark, the line says where the player stands.
  void Say(uint32_t id, const std::string& text, const items::Stack& link,
           bool mark);
  void Whisper(uint32_t id, const protocol::Whisper& whisper,
               const items::Stack& link, bool mark);
  void SayNearby(uint32_t id, const std::string& text, const items::Stack& link,
                 bool mark);
  void Mark(uint32_t id, protocol::Chat& line);
  /// The stack of theirs that a line links, or an empty one without a link.
  /// None when they don't hold it, which they're told.
  std::optional<items::Stack> Linked(uint32_t id, const items::Stack& link);
  void Emote(uint32_t id, uint32_t emote);
  void Roll(uint32_t id, uint32_t most);
  /// Serialized once, for the players who can see the player, them included.
  void SendNearby(uint32_t id, const protocol::World& told);
  void Talk(uint32_t id, const protocol::Talk& talk);
  void Learn(uint32_t id, const protocol::Learn& learn);
  void Buy(uint32_t id, const protocol::Buy& buy);
  void TakeQuest(uint32_t id, const protocol::Quest& quest);
  void TurnIn(uint32_t id, const protocol::Quest& quest);
  void GiveUp(uint32_t id, uint32_t quest);
  bool GameMaster(uint32_t id);
  void Teleport(uint32_t id, const protocol::Position& to);
  void Summon(uint32_t id, const protocol::Summon& summon);
  void SideWith(uint32_t id, const protocol::Side& side);
  void Vanish(uint32_t id);
  void Shield(uint32_t id);
  /// For a game master. The campus file has the minutes left out, or 0.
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
  /// Saves the players and passes their leases on. Returns how many it told.
  int Move(const std::vector<uint32_t>& ids, const std::string& host,
           uint16_t port);
  /// Saves players where they came from while Consul has no home for them.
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
  /// From its hours, and from Redis when an admin has opened it.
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
  /// Says "try again" for MySQL's errors, and the refusal's words for others.
  void Refuse(uint32_t id, const absl::Status& why);
  void Refuse(uint32_t id, const Sentence& why,
              protocol::Channel channel = protocol::CHANNEL_WORLD);
  void Notify(uint32_t id, const Sentence& said,
              protocol::Channel channel = protocol::CHANNEL_WORLD);
  void Notify(uint32_t id, const protocol::Message& message,
              protocol::Channel channel = protocol::CHANNEL_WORLD,
              bool refused = false);
  void Receive();
  /// One input per player a tick, before the world steps.
  void ApplyInputs();
  void Tick();
  void SaveChanged(const std::vector<WarKill>& kills = {});
  void RenewLeases();
  /// One transaction. Returns the players whose leases it lost, unsaved.
  absl::StatusOr<std::set<uint32_t>> Save(
      const std::vector<uint32_t>& ids,
      const std::optional<Traded>& traded = std::nullopt,
      const std::vector<WarKill>& kills = {});
  /// Closes the session without saving. The kind is for the metrics.
  void Drop(uint32_t id, const char* kind, std::string_view why);
  void RecordEvents(const std::vector<Event>& happened);
  /// After the world, for clients over TCP to have the units first.
  void ShowEvents(const std::vector<Event>& happened);
  void Broadcast();
  /// Returns how long the search for what clients already have took.
  std::chrono::nanoseconds BroadcastCopy(uint32_t copy_id, const Copy& copy,
                                         bool full,
                                         const protocol::Battle& battle,
                                         Tally& tally);
  /// The units owed the most first, up to the client's budget.
  std::vector<Piece> Delta(
      uint32_t id, uint32_t copy_id, const View& view, const Player& player,
      const absl::flat_hash_map<uint32_t, Serialized>& players,
      const absl::flat_hash_map<uint32_t, Serialized>& monsters, Origin origin,
      int64_t sent, bool full, std::vector<std::string>& ids, Tally& tally);
  void SendChat();
  void SendBags();
  void SendQuests();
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
  /// The instance as Consul and the leases name it.
  std::string instance_;
  uint32_t seed_;
  Copies copies_;
  Metrics& metrics_;
  Tokens& tokens_;
  Players& players_;
  Guilds& guilds_;
  Events& events_;
  Storyteller& storyteller_;
  /// battles_ is nullptr for a world, and closes_ empty while it's closed.
  Battles* battles_;
  std::optional<int64_t> closes_;
  /// The minutes everyone last heard, in the countdown.
  int64_t fights_ = 0;
  int64_t told_ = 0;
  std::chrono::steady_clock::time_point window_read_;
  bool warned_ = false;
  std::optional<protocol::WorldListing> home_;
  std::set<std::string> game_masters_;
  /// For /battle in a world, or nullptr when it can't open Campus Martius.
  Battles* caller_ = nullptr;
  /// Set by game masters, by the land's place in the lands.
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
  /// These stay after a player leaves, until the server stops.
  std::map<uint32_t, std::chrono::steady_clock::time_point> mutes_;
  std::map<uint32_t, Membership> members_;
  std::set<uint32_t> guild_news_;
  Parties parties_;
  std::string live_party_;
  uint32_t live_party_id_ = 0;
  /// As last sent, to skip parties that haven't changed.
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
  /// What each client got in its last worlds, to leave out of the next.
  std::map<uint32_t, Remembered> remembered_;
  /// By when it was sent, the newest world each client has whole.
  std::map<uint32_t, int64_t> seen_;
  /// By revision.
  std::map<uint32_t, uint32_t> sent_bags_;
  std::map<uint32_t, uint32_t> sent_quests_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_SERVER_H_
