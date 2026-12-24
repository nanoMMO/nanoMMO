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
#include "server/net/game_masters.h"
#include "server/net/guild_service.h"
#include "server/net/held_players.h"
#include "server/net/party_service.h"
#include "server/net/player_actions.h"
#include "server/net/session.h"
#include "server/net/snapshots.h"
#include "server/net/updates.h"
#include "server/storage/chat_log.h"
#include "server/storage/deliveries.h"
#include "server/storage/players.h"
#include "server/telemetry/events.h"
#include "server/telemetry/metrics.h"
#include "server/world/battles.h"
#include "server/world/copies.h"
#include "server/world/guilds.h"
#include "server/world/inputs.h"
#include "server/world/storyteller.h"
#include "server/world/wars.h"
#include "server/world/world.h"

namespace nanommo {

/// A world server. One thread runs the io_context with the sessions, the 20 Hz
/// tick and the calls to Redis and MySQL.
///
/// ```
///  client --Input, TCP--> Inputs::Take(), queued per player
///                                  |
///  Tick()                          v
///  +----------------------------------------------------------+
///  | ApplyInputs         one queued input per player          |
///  | GuildService        reads the wars from MySQL, every 5 s |
///  | Copies::Step        World::Step() per copy               |
///  | RecordEvents        XADD events -------> Redis, recorder |
///  | HeldPlayers         HSET player:<id> --> Redis, saver    |
///  |                     EVAL leases, 1 s --> Redis           |
///  | Snapshots           units in view, UDP -> clients        |
///  | Updates             bags, quests, TCP --> clients        |
///  | ChatService, GuildService, PartyService -> clients       |
///  +----------------------------------------------------------+
/// ```
///
/// Stories, Consul and deliveries run on other threads, and post their results
/// back to the io_context.
///
/// The server owns the sockets, the logins and the order of the tick. The parts
/// above own the data of their subject, and reach players through Clients and
/// Copies.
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
    Tokens& tokens;
    Players& players;
    Guilds& guilds;
    Events& events;
    Storyteller& storyteller;
    /// Makes the server run Campus Martius in place of a regular world.
    Battles* battles = nullptr;
    /// Runs /battle in a regular world.
    Battles* caller = nullptr;
    Deliveries* deliveries = nullptr;
    ChatLog* chat_log = nullptr;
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

  /// Instance that Campus Martius sends its players back to.
  void SetHome(std::optional<protocol::WorldListing> home);

  /// Character names.
  void SetGameMasters(std::set<std::string> names);

  /// Adds players to the leader's party at login.
  void SetLiveParty(std::string leader);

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
  /// Returns the player's id, or 0 for a client it turned down.
  uint32_t HandleHello(Session& session, const std::string& bytes);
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
  Tokens& tokens_;
  Players& players_;
  Events& events_;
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
