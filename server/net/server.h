#ifndef NANOMMO_SERVER_NET_SERVER_H_
#define NANOMMO_SERVER_NET_SERVER_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/time/time.h"
#include "asio/io_context.hpp"
#include "asio/ip/tcp.hpp"
#include "asio/ip/udp.hpp"
#include "asio/ssl/context.hpp"
#include "asio/steady_timer.hpp"

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "server/login/consul.h"
#include "server/login/tokens.h"
#include "server/net/campus_martius.h"
#include "server/net/chat_service.h"
#include "server/net/clients.h"
#include "server/net/friend_service.h"
#include "server/net/game_masters.h"
#include "server/net/guild_service.h"
#include "server/net/held_players.h"
#include "server/net/party_service.h"
#include "server/net/player_actions.h"
#include "server/net/session.h"
#include "server/net/snapshots.h"
#include "server/net/storyteller.h"
#include "server/net/updates.h"
#include "server/storage/battles.h"
#include "server/storage/chat_log.h"
#include "server/storage/deliveries.h"
#include "server/storage/guilds.h"
#include "server/storage/players.h"
#include "server/storage/storage_thread.h"
#include "server/telemetry/events.h"
#include "server/telemetry/metrics.h"
#include "server/telemetry/tracing.h"
#include "server/world/copies.h"
#include "server/world/inputs.h"
#include "server/world/wars.h"
#include "server/world/world.h"

namespace nanommo {

/// A world server. One thread runs the io_context with the sessions, the 20 Hz
/// tick and the saves to Redis. StorageThread has the calls to MySQL.
///
/// ```
///  client --Input, TCP--> Inputs::Take(), queued per player
///                                  |
///  Tick()                          v
///  +----------------------------------------------------------+
///  | ApplyInputs         one queued input per player          |
///  | GuildService        asks for the wars, every 5 s         |
///  | Copies::Step        World::Step() per copy               |
///  | RecordEvents        XADD events -------> Redis, recorder |
///  | HeldPlayers         HSET player:<id> --> Redis, saver    |
///  |                     EVAL leases, 1 s --> Redis           |
///  | Snapshots           units in view, UDP -> clients        |
///  | Updates             bags, quests, TCP --> clients        |
///  | ChatService, GuildService, FriendService,                |
///  | PartyService                    news, TCP --> clients    |
///  +----------------------------------------------------------+
/// ```
///
/// Storage, stories, Consul, deliveries and the chat of the world's other
/// instances run on other threads, and post their results back to the
/// io_context.
///
/// The server owns the sockets, the logins and the order of the tick. The
/// services above keep their data private, and reach players through Clients
/// and Copies.
class Server {
 public:
  struct Settings {
    /// The world's name, as players see it.
    std::string name;
    uint32_t seed = 1;
    std::chrono::nanoseconds interval;
  };

  /// All of these outlive the server.
  struct Services {
    Metrics& metrics;
    /// Over a Redis connection of the io_context thread, for the tick's saves.
    Tokens& tokens;
    PlayerCache& players;
    Events& events;
    StorageThread& storage;
    /// Makes the server run Campus Martius in place of a regular world.
    Battles* battles = nullptr;
    /// Runs /battle in a regular world.
    Battles* caller = nullptr;
    Deliveries* deliveries = nullptr;
    ChatLog* chat_log = nullptr;
    /// Without one, NPCs tell no stories.
    Storyteller* storyteller = nullptr;
  };

  static absl::StatusOr<std::unique_ptr<Server>> Create(
      asio::io_context& io, uint16_t port, asio::ssl::context& tls,
      Settings settings, const Content& content, const Services& services);

  int players() const;

  /// Unix seconds, 0 while Campus Martius is closed.
  int64_t closes() const { return campus_.closes(); }

  /// Unix seconds, 0 while closed or without a lobby phase.
  int64_t fights() const { return campus_.fights(); }

  void SetCampus(std::optional<CampusListing> campus);

  /// Instance that Campus Martius sends the players back to.
  void SetHome(std::optional<protocol::WorldListing> home);

  /// Character names.
  void SetGameMasters(std::set<std::string> names);

  /// Adds players to the leader's party at login.
  void SetLiveParty(std::string leader);

  /// What another instance of this world told, from a ChatFeed.
  void Hear(const ChatNews& news) { chat_.Hear(news); }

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
  Server(asio::io_context& io, asio::ssl::context& tls, Settings settings,
         const Content& content, const Services& services);

  absl::Status Start(uint16_t port);
  void Accept();

  /// A login under way.
  struct Greeting {
    std::shared_ptr<Session> session;
    /// The session's player, 0 until Join().
    std::shared_ptr<uint32_t> id;
    protocol::Hello hello;
    absl::Time arrived;
    /// Parent span, stored with the token.
    SpanContext issuer;
  };

  /// What a login takes from Redis and MySQL.
  struct Loaded {
    std::string lease;
    Player player;
    absl::StatusOr<Membership> guild;
    absl::StatusOr<FriendService::List> friends;
  };

  /// Redeems the token, takes the lease and loads the player on the storage
  /// thread. The session reads nothing more until then.
  ///
  /// ```
  ///  io_context thread                      storage thread
  ///   Hello --> HandleHello: Pause()
  ///               |--Redeem(token)--------------->|
  ///             Admit <---------------------------|  refuses a second login
  ///               |--Lease, Load, Guilds::Of----->|
  ///             Join <----------------------------|  Resume()
  /// ```
  void HandleHello(Greeting greeting, const std::string& bytes);
  void Admit(Greeting greeting, const absl::StatusOr<uint32_t>& id);
  static absl::StatusOr<Loaded> Load(Stores& stores, const std::string& world,
                                     const std::string& instance, uint32_t id,
                                     const SpanContext& issuer,
                                     absl::Time arrived);
  void Join(const Greeting& greeting, uint32_t id, Loaded loaded);
  void HandleInput(uint32_t id, const protocol::Input& input);
  void Leave(uint32_t id);
  void Receive();
  void Tick();
  /// Applies one queued input per player.
  void ApplyInputs();
  void ClaimDeliveries();
  /// Logs and counts what happened in the battle.
  void CountBattle();
  /// The kills that score, each with an id for the saver.
  std::vector<WarKill> Scored(std::vector<WarKill> kills);
  void RecordEvents(const std::vector<Event>& happened);
  void CountUnits();
  void SendNews(const std::vector<Event>& happened);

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
  Metrics& metrics_;
  PlayerCache& players_;
  Events& events_;
  StorageThread& storage_;
  /// Players whose login is under way.
  std::set<uint32_t> joining_;
  std::map<std::string, uint32_t> udp_tokens_;
  bool handing_over_ = false;
  std::chrono::steady_clock::time_point claimed_;
  Scoring scoring_;
  Inputs inputs_;
  Copies copies_;
  // Each refers to those above it.
  Clients clients_;
  HeldPlayers held_;
  GuildService guilds_;
  FriendService friends_;
  ChatService chat_;
  PartyService parties_;
  CampusMartius campus_;
  GameMasters game_masters_;
  PlayerActions actions_;
  Updates updates_;
  Snapshots snapshots_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_SERVER_H_
