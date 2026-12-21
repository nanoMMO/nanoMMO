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

/// Where a player came into Campus Martius from, which is where they're saved,
/// and where they go back to.
struct Return {
  int land = 0;
  Coordinate x;
  Coordinate z;
};

class Server {
 public:
  /// Starts the server or says why not, with TLS clients through the context.
  /// The name parts its players from other worlds', the seed makes terrain, and
  /// battles make it Campus Martius, open on hours or by an admin.
  static absl::StatusOr<std::unique_ptr<Server>> Create(
      asio::io_context& io, uint16_t port, asio::ssl::context& tls,
      std::chrono::nanoseconds interval, std::string name, uint32_t seed,
      const Content& content, Metrics& metrics, Tokens& tokens,
      Players& players, Guilds& guilds, Events& events,
      Storyteller& storyteller, Battles* battles = nullptr);

  /// In all its lands.
  int players() const;

  /// When its world's Campus Martius closes, in seconds since the epoch, while
  /// it's open, or 0: as Campus Martius, its own, and as a world, as Consul
  /// has it.
  int64_t closes() const;

  /// When Campus Martius's fight starts after its lobbies, in seconds since
  /// the epoch, as closes() has it, or 0 without lobbies or while it's closed.
  int64_t fights() const;

  /// As a world, where its Campus Martius is, and until when it's open, as
  /// Consul has it, or nothing while Consul has none. As it opens, each of the
  /// world's sworn players here hears.
  void SetCampus(std::optional<CampusListing> campus);

  /// As Campus Martius, its world's newest instance, which its players go back
  /// to as it closes, or nothing while Consul has none.
  void SetHome(std::optional<protocol::WorldListing> home);

  /// The characters, by name, whose game masters' commands the server takes.
  /// The other players' it drops without a word, as if they hadn't asked.
  void SetGameMasters(std::set<std::string> names);

  /// Puts each player who logs in, game masters aside, into the party of the
  /// character of that name, which leads it once they're in, as on the stream.
  void SetLiveParty(std::string leader);

  void SetCaller(Battles* caller);

  void SetDeliveries(Deliveries* deliveries);

  /// Keeps the world's and the guilds' last lines, which players read as they
  /// log in, and whispers to those offline, or none without one.
  void SetChatLog(ChatLog* log);

  /// Hands the players to the world's next instance at the host and port
  /// players reach, saving them, stopping ticks and joins, handing over leases
  /// and telling clients where to go as Move does. Returns how many it told.
  int HandOver(const std::string& host, uint16_t port);

  /// The port it listens on, over TCP and UDP. Given port zero, Create has the
  /// system pick a free one.
  uint16_t port() const;

 private:
  Server(asio::io_context& io, asio::ssl::context& tls,
         std::chrono::nanoseconds interval, std::string name, uint32_t seed,
         const Content& content, Metrics& metrics, Tokens& tokens,
         Players& players, Guilds& guilds, Events& events,
         Storyteller& storyteller, Battles* battles);

  absl::Status Start(uint16_t port);
  /// The World of the copy the player's in, or nullptr.
  World* WorldOf(uint32_t id);
  void Accept();
  uint32_t HandleHello(Session& session, const std::string& bytes);
  void Leave(uint32_t id);
  /// The lines of chat, with the item each links, which is an empty stack
  /// for a line that links none.
  /// With mark, the line marks where the player stands.
  void Say(uint32_t id, const std::string& text, const items::Stack& link,
           bool mark);
  void Whisper(uint32_t id, const protocol::Whisper& whisper,
               const items::Stack& link, bool mark);
  void SayNearby(uint32_t id, const std::string& text, const items::Stack& link,
                 bool mark);
  /// Puts where the player stands on the line, their land and place.
  void Mark(uint32_t id, protocol::Chat& line);
  /// The stack the player holds of the item a line links, in the bag or worn,
  /// matched by its id and serial, or an empty one for a line without a link.
  /// Nothing when they hold none, which they're told, and the line isn't said.
  std::optional<items::Stack> Linked(uint32_t id, const items::Stack& link);
  /// The player strikes the emote's pose, and the players nearby read what
  /// they do.
  void Emote(uint32_t id, uint32_t emote);
  /// The world rolls the player's dice, and the players nearby read the
  /// number, from the chat's bucket.
  void Roll(uint32_t id, uint32_t most);
  /// Sends the world, serialized once, to the players of the land of the
  /// player whose cells are near the cell of the player, as far as players see
  /// one another, which takes in the player too.
  void SendNearby(uint32_t id, const protocol::World& told);
  void Talk(uint32_t id, const protocol::Talk& talk);
  void Learn(uint32_t id, const protocol::Learn& learn);
  void Buy(uint32_t id, const protocol::Buy& buy);
  void TakeQuest(uint32_t id, const protocol::Quest& quest);
  void TurnIn(uint32_t id, const protocol::Quest& quest);
  void GiveUp(uint32_t id, uint32_t quest);
  /// Whether the player's character is one of the game masters.
  bool GameMaster(uint32_t id);
  void Teleport(uint32_t id, const protocol::Position& to);
  void Summon(uint32_t id, const protocol::Summon& summon);
  void SideWith(uint32_t id, const protocol::Side& side);
  void Vanish(uint32_t id);
  void Shield(uint32_t id);
  /// Opens Campus Martius for a game master, with the minutes of lobbies,
  /// or the campus file's, and then of fighting, or the file's for 0.
  void CallBattle(uint32_t id, uint32_t minutes,
                  std::optional<uint32_t> lobby = std::nullopt);
  void SetTime(uint32_t id, const protocol::SetTime& time);
  void SetWeather(uint32_t id, const protocol::SetWeather& weather);
  void GiveItem(uint32_t id, const protocol::Give& give);
  void GiveGold(uint32_t id, uint32_t gold);
  void Teach(uint32_t id, const std::string& skill);
  /// The player of that name playing here, by their id, or 0.
  uint32_t PlayerNamed(std::string_view name) const;
  void KickOut(uint32_t id, const std::string& name);
  void Mute(uint32_t id, const protocol::Mute& mute);
  /// Whether the player is muted, which they hear, with the minutes left.
  bool Muted(uint32_t id);
  /// Bans the account of the character of that name, kicking them out if
  /// they play here, or lifts its ban.
  void Ban(uint32_t id, const std::string& name, bool banned);
  void Report(uint32_t id, const protocol::Report& report);
  void Enlist(uint32_t id, uint32_t npc);
  /// The herald sends the player to their base in Campus Martius, while it's
  /// open, with over a minute left.
  void March(uint32_t id, uint32_t npc);
  /// Sends the players to another instance of the world, at the host and port
  /// players reach it at: saves them, hands their leases to it, and tells each
  /// client where to go, with a token to enter with. Returns how many it told.
  int Move(const std::vector<uint32_t>& ids, const std::string& host,
           uint16_t port);
  /// As Campus Martius, once it's closed, sends everyone here back to their
  /// world's newest instance, or, while Consul has none, saves them where they
  /// came from, and closes their sessions.
  void SendHome();
  /// Where the player came into Campus Martius from, or nullptr.
  const Return* ReturnOf(uint32_t id) const;
  /// A line to each player on this instance.
  void TellEveryone(const Sentence& said);
  /// As Campus Martius, what everyone hears as it closes: that it has, and
  /// which faction had the highest score, if one did.
  Sentence Closed() const;
  void Item(uint32_t id, const protocol::ItemAction& action);
  void Trade(uint32_t id, const protocol::TradeAction& action);
  void Duel(uint32_t id, const protocol::DuelAction& action);
  void Craft(uint32_t id, const protocol::CraftAction& action);
  /// Casts or reels in for the player, at crafting's rate, or tells them
  /// why not.
  void Fish(uint32_t id, const protocol::FishAction& action);
  /// A line said to the guild links the item, as Say's do.
  void Guild(uint32_t id, const protocol::GuildAction& action,
             const items::Stack& link, bool mark);
  void Found(uint32_t id, const std::string& name);
  /// Asks the player of that name in, if they're playing in this world.
  void Ask(uint32_t id, const std::string& name);
  void Join(uint32_t id);
  void QuitGuild(uint32_t id);
  void SetRank(uint32_t id, uint32_t player, protocol::Rank rank);
  void Kick(uint32_t id, uint32_t player);
  void Disband(uint32_t id);
  /// The leader asks the guild of that name to war, or says yes to it.
  void AskToWar(uint32_t id, const std::string& name);
  /// Reads the world's wars from MySQL, every few seconds, and tells the
  /// guilds whose war has started, scored or ended.
  void ReadWars();
  /// Both guilds hear of each kill in their war.
  void TellKills(const std::vector<WarKill>& kills);
  /// As Campus Martius, whether it's open, and until when, once a second:
  /// from its hours, and from Redis, should an admin have called it open.
  void ReadWindow();
  /// As Campus Martius in its lobbies, counts down to the fight in the chat,
  /// and once it's time, takes the lobbies' players to their bases.
  void StartFight();
  void Claim(std::set<uint32_t> ids);
  void Deliver(const Delivery& delivery);
  /// The war the guild's in, or nullptr.
  const War* WarOf(uint32_t guild) const;
  /// To the guild's players in this world, at once, over TCP.
  void GuildSay(uint32_t id, const std::string& text, const items::Stack& link,
                bool mark);
  /// Tells the player who of their guild is playing here, and the rest of
  /// the guild that they came online, or, with online false, went offline.
  void GuildOnline(uint32_t id, bool online);
  /// Sends a player who's logged in the world's and their guild's last lines,
  /// and the whispers that waited for them.
  void SendEarlier(uint32_t id);
  /// Sends each of the guild's players here a line from the server.
  void TellGuild(uint32_t guild, const Sentence& news,
                 protocol::Channel channel = protocol::CHANNEL_WORLD);
  /// Sends each of the guild's players here its roster with the next news.
  void RefreshGuild(uint32_t guild);
  /// Tells the player why their guild action, ban or report failed, in the
  /// refusal's sentence when it's about what they asked, and with "try again"
  /// when it's MySQL.
  void Refuse(uint32_t id, const absl::Status& why);
  void Refuse(uint32_t id, const Sentence& why,
              protocol::Channel channel = protocol::CHANNEL_WORLD);
  /// Sends the player a line from the server, which has no name: a sentence,
  /// which their client says in its player's language.
  void Notify(uint32_t id, const Sentence& said,
              protocol::Channel channel = protocol::CHANNEL_WORLD);
  void Notify(uint32_t id, const protocol::Message& message,
              protocol::Channel channel = protocol::CHANNEL_WORLD,
              bool refused = false);
  void Receive();
  /// Each player's next numbered input, one a tick, before the world steps.
  void ApplyInputs();
  void Tick();
  /// Everyone who's changed since they were last saved, once a tick, with
  /// the tick's war kills.
  void SaveChanged(const std::vector<WarKill>& kills = {});
  /// Keeps this instance's leases on its players, once a second.
  void RenewLeases();
  /// Saves players changed since their last save into Redis as one, per tick,
  /// per finished trade and per leaver, with trade records and war kills.
  /// Returns those whose leases it lost, saving none, or the Redis error.
  absl::StatusOr<std::set<uint32_t>> Save(
      const std::vector<uint32_t>& ids,
      const std::optional<Traded>& traded = std::nullopt,
      const std::vector<WarKill>& kills = {});
  /// Closes the player's session without saving them, as another instance
  /// has them, or what they have here can't be saved, and says why. They're
  /// counted by the kind of why: "lease" or "trade".
  void Drop(uint32_t id, const char* kind, std::string_view why);
  /// What happened in the worlds this tick, into the events stream.
  void RecordEvents(const std::vector<Event>& happened);
  /// To each player near what happened, in their copy, after the world, so
  /// that a client getting the world over TCP has the units it's about first.
  void ShowEvents(const std::vector<Event>& happened);
  void Broadcast();
  /// The copy, by its id, with how long Campus Martius has left, while it's
  /// open. Returns how long finding what its clients have already took, and
  /// counts their pieces in the tally.
  std::chrono::nanoseconds BroadcastCopy(uint32_t copy_id, const Copy& copy,
                                         bool full,
                                         const protocol::Battle& battle,
                                         Tally& tally);
  /// The pieces for the player's client under its budget, units in view changed
  /// since its whole world or with names due, most owed first, then ids for the
  /// rest (Choose), whose bytes it keeps. It remembers and tallies them.
  std::vector<Piece> Delta(
      uint32_t id, uint32_t copy_id, const View& view, const Player& player,
      const absl::flat_hash_map<uint32_t, Serialized>& players,
      const absl::flat_hash_map<uint32_t, Serialized>& monsters, Origin origin,
      int64_t sent, bool full, std::vector<std::string>& ids, Tally& tally);
  void SendChat();
  /// To each player whose bag has changed since we last sent it.
  void SendBags();
  /// To each player as they join, and as their quests change.
  void SendQuests();
  /// To each player as they join, and as their guild changes.
  void SendGuilds();
  /// To each player whose trade opened, changed or ended this tick.
  void SendTrades();
  /// To each player whose duel was asked for, counted down, started or ended.
  void SendDuels();
  void ActInParty(uint32_t id, const protocol::PartyAction& action);
  /// Asks the player of that name to join the party, if they're playing here.
  void InviteToParty(uint32_t id, const std::string& name);
  void JoinLiveParty(uint32_t id, const std::string& name);
  /// Takes the player out of their party, which its other players hear of.
  void LeaveParty(uint32_t id);
  /// Each party to its players, as it changes, its health five times a
  /// second, and to those who've left one or been asked to join one.
  void SendParties();
  /// The guild's roster from MySQL, with who's playing here, and their level
  /// as it is now.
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
  /// The instance's id, its world's and its port's, as Consul has it, which
  /// its leases on its players name.
  std::string instance_;
  uint32_t seed_;
  Copies copies_;
  Metrics& metrics_;
  Tokens& tokens_;
  Players& players_;
  Guilds& guilds_;
  Events& events_;
  Storyteller& storyteller_;
  /// As Campus Martius, when an admin's called it open until, or nullptr for
  /// a world.
  Battles* battles_;
  std::optional<int64_t> closes_;
  /// When the fight starts, while the lobbies last, and the minutes to it
  /// that everyone last heard.
  int64_t fights_ = 0;
  int64_t told_ = 0;
  std::chrono::steady_clock::time_point window_read_;
  /// Whether everyone here heard that it closes in a minute.
  bool warned_ = false;
  /// As Campus Martius, its world's newest instance, and where each player
  /// came from.
  std::optional<protocol::WorldListing> home_;
  /// The characters whose game masters' commands the server takes, by name.
  std::set<std::string> game_masters_;
  /// Where /battle opens Campus Martius, or nullptr, for a server that can't.
  Battles* caller_ = nullptr;
  /// What game masters have pinned over each land, by its place in the lands.
  std::map<int, SkyOverride> skies_;
  std::map<uint32_t, Return> returns_;
  /// As Campus Martius, each faction's kills since it last opened, by its id.
  std::map<uint32_t, uint32_t> kills_;
  /// As a world, its Campus Martius.
  std::optional<CampusListing> campus_;
  std::map<uint32_t, std::shared_ptr<Session>> sessions_;
  std::map<std::string, uint32_t> udp_tokens_;
  std::map<uint32_t, asio::ip::udp::endpoint> udp_clients_;
  std::map<uint32_t, Progress> saved_;
  /// The lease this instance has on each of its players, as Redis has it.
  std::map<uint32_t, std::string> leases_;
  std::chrono::steady_clock::time_point renewed_;
  int broadcasts_ = 0;
  Views views_;
  Cells field_cells_;
  bool handing_over_ = false;
  /// What the players said since the last tick.
  protocol::World chat_;
  /// How often a player can ask for a kind of thing, with buckets for chat,
  /// stories, the bag, guilds, duels, crafting and reports.
  struct Limits {
    TokenBucket chat;
    TokenBucket story;
    TokenBucket item;
    TokenBucket guild;
    TokenBucket duel;
    TokenBucket craft;
    TokenBucket report;
  };
  /// The limits of the players here, by their ids, which come and go with
  /// their sessions.
  std::map<uint32_t, Limits> limits_;
  /// When each player muted here can talk again, by their id, which stays
  /// after they leave, until the server stops.
  std::map<uint32_t, std::chrono::steady_clock::time_point> mutes_;
  /// The guild of each player here who's in one.
  std::map<uint32_t, Membership> members_;
  /// The players whose guild we've to send them.
  std::set<uint32_t> guild_news_;
  Parties parties_;
  /// The leader of the party everyone joins as they log in, by their name,
  /// or none, and the party, by its id.
  std::string live_party_;
  uint32_t live_party_id_ = 0;
  /// The players whose party we've to send them, and each party as it was
  /// last sent, by its id.
  std::set<uint32_t> party_news_;
  std::map<uint32_t, std::string> sent_parties_;
  int party_ticks_ = 0;
  /// The world's wars, as MySQL had them when we last read them, and when
  /// that was.
  std::vector<War> wars_;
  std::chrono::steady_clock::time_point wars_read_;
  /// Which of the war kills here score.
  Scoring scoring_;
  Deliveries* deliveries_ = nullptr;
  ChatLog* chat_log_ = nullptr;
  std::chrono::steady_clock::time_point claimed_;
  std::set<uint32_t> waiting_;
  /// Each player's numbered inputs that haven't been applied yet, and the
  /// last one that has.
  Inputs inputs_;
  /// What each client was sent in its last worlds, to leave out of the next
  /// what it has.
  std::map<uint32_t, Remembered> remembered_;
  /// The newest world each client has whole, by when it was sent.
  std::map<uint32_t, int64_t> seen_;
  /// The revision of each player's bag we sent them last.
  std::map<uint32_t, uint32_t> sent_bags_;
  /// And of their quests.
  std::map<uint32_t, uint32_t> sent_quests_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_SERVER_H_
