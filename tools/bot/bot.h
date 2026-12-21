#ifndef NANOMMO_TOOLS_BOT_BOT_H_
#define NANOMMO_TOOLS_BOT_BOT_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "asio/io_context.hpp"
#include "asio/ip/tcp.hpp"
#include "asio/ip/udp.hpp"
#include "asio/ssl/context.hpp"
#include "asio/steady_timer.hpp"

#include "common/content/content.h"
#include "common/protocol/framing.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/parts.h"
#include "common/protocol/tls.h"
#include "tools/bot/follow.h"
#include "tools/bot/quests.h"
#include "tools/bot/wander.h"
#include "tools/bot/war.h"

namespace nanommo {

class Bot {
 public:
  /// Finds talking NPCs by their content kinds and what items do through the
  /// items. A bot with a side is at war, its seed picks the faction it swears
  /// to, and with campus it fights rivals in Campus Martius while it's open.
  Bot(asio::io_context& io, asio::ssl::context& tls, uint32_t seed, bool udp,
      const Content& content, std::optional<Side> side = std::nullopt,
      bool campus = false);

  Bot(const Bot&) = delete;
  Bot& operator=(const Bot&) = delete;

  void Start(const asio::ip::tcp::resolver::results_type& server,
             const std::string& token);

  bool connected() const { return connected_; }

  /// Where the bot's world told it to go, once it hands its players over.
  const std::optional<protocol::Move>& move() const { return move_; }

  /// Closes the connection, as a player who goes elsewhere does.
  void Leave();

  const std::vector<int64_t>& newest() const { return newest_; }

  /// Has it stroll round the town at a walk and stand about, as a visitor
  /// does, without quests, fights or trips through a gate.
  void set_stroll(bool stroll) { stroll_ = stroll; }

  /// Has it stand where it is, as a game master who walks through no gate.
  void set_still(bool still) { still_ = still; }

  /// Sends what's set in `input` once, on top of the keys it holds, as a
  /// player's one-off action: something to say, a skill, or a game master's
  /// command. Nothing while it's not connected.
  void Act(const protocol::Input& input);

  /// Has a strolling bot go after the player of that name until then, and
  /// stay near them, before it strolls again.
  void Follow(std::string name, std::chrono::steady_clock::time_point until);

  /// Has a strolling bot go out and do what other bots do, quests and fights
  /// near the town, until then, before it comes back to stroll.
  void Hunt(std::chrono::steady_clock::time_point until);

  /// Has a strolling bot go up to the player of that name and ask them to
  /// duel, until then or until the duel's over.
  void Challenge(std::string name, std::chrono::steady_clock::time_point until);

  /// The sky over it, as its world last had it.
  protocol::Sky sky() const { return parts_.world().sky(); }

  /// Where it stands, as its world last had it.
  protocol::Position place() const {
    protocol::Position at;
    at.set_x_cm(static_cast<int32_t>(x_ * 100.0f));
    at.set_z_cm(static_cast<int32_t>(z_ * 100.0f));
    return at;
  }

  /// The skills it knows, from its world.
  const std::vector<uint32_t>& skills() const { return skills_; }

  const std::string& name() const { return name_; }

  /// Its guild, as the server last sent it.
  const protocol::Guild& guild() const { return guild_; }

  /// Has it say yes when the guild of that name asks it in, as a town's
  /// viewers do to the town's guild.
  void set_joins(std::string guild) { joins_ = std::move(guild); }

  std::chrono::steady_clock::duration lost() const;

 private:
  void Greet(const std::string& token, const std::string& host,
             std::error_code error);
  void Read();
  void HelloOverUdp();
  void ReceiveOverUdp();
  void Receive(std::string_view bytes);
  void Wander();
  void Stroll();
  /// Adds a skill it knows to the input, at random, with one in four.
  void UseASkill(protocol::Input& input);
  /// Writes the input to the server, after any still being written.
  void Send(const protocol::Input& input);
  /// Each of the server's ticks, as the client does: the keys as they are,
  /// and the newest world the bot has whole.
  void Tick();
  void Write(std::string frame);
  /// Wanders again once the wait is over.
  void WanderIn(std::chrono::milliseconds wait);
  void Stop();

  TlsStream stream_;
  asio::ip::udp::socket udp_socket_;
  asio::steady_timer timer_;
  asio::steady_timer hello_timer_;
  asio::steady_timer tick_timer_;
  std::mt19937 random_;
  bool udp_;
  // Beside udp_, which keeps the bools together in memory.
  bool udp_worlds_ = false;
  bool connected_ = false;
  const Content& content_;
  std::string token_;
  std::array<char, 65536> buffer_;
  std::array<char, 2048> datagram_;
  FrameReader reader_;
  std::vector<int64_t> newest_;
  /// What's to be written, the one being written first.
  std::deque<std::string> outbox_;
  /// The keys the bot holds down, as it last sent them.
  protocol::Input keys_;
  std::string name_;
  float x_ = 0.0f;
  float z_ = 0.0f;
  uint32_t land_ = 0;
  std::optional<Trip> trip_;
  int stay_ = 0;
  /// The monster the bot swings at, by its id, while it hunts.
  uint32_t hunting_ = 0;
  /// The storyteller in the bot's land, once the bot has seen it.
  std::optional<protocol::Npc> storyteller_;
  /// Whether the trip goes to the storyteller, for a story.
  bool asking_ = false;
  /// The skills the bot knows, from its world.
  std::vector<uint32_t> skills_;
  int health_ = 0;
  int max_health_ = 0;
  /// At war, or in Campus Martius, the enemy it's after, by their id.
  uint32_t enemy_ = 0;
  /// Whether the bot's dead, and if so, whether its wait is over.
  bool dead_ = false;
  bool can_respawn_ = false;
  /// Whether it's running out of a monster's skill on its way.
  bool stepping_out_ = false;
  /// Whether its side's guild, or the guild it joins, has asked it in.
  bool asked_in_ = false;
  std::string joins_;
  protocol::Inventory bag_;
  /// When it last drank something, which it does once its cooldown's over.
  std::chrono::steady_clock::time_point drank_;
  /// The world around the bot, put together from its parts as a client does,
  /// for the monsters and NPCs in it.
  Parts parts_;
  protocol::Quests quests_;
  /// What the trip's for, if it's for a quest, or an oath.
  std::optional<Errand> errand_;
  std::optional<protocol::Move> move_;
  /// At war, its side, its guild as the server last sent it, and the recruit
  /// its leader asks next.
  std::optional<Side> side_;
  protocol::Guild guild_;
  std::size_t recruit_ = 0;
  /// Who a strolling bot follows, and until when, their id once it's seen
  /// them, how it keeps to its place near them, where it last asked the world
  /// to walk it from further off, and when, and the fight it helps them with.
  std::string following_;
  std::chrono::steady_clock::time_point follow_until_;
  uint32_t followed_ = 0;
  KeepingUp keeping_up_;
  bool walking_up_ = false;
  std::chrono::steady_clock::time_point walked_;
  Assist assist_;
  std::optional<std::chrono::steady_clock::time_point> lost_since_;
  /// Until when a strolling bot hunts, and who it challenges, until when,
  /// and when it last asked them.
  std::chrono::steady_clock::time_point hunt_until_;
  std::string challenging_;
  std::chrono::steady_clock::time_point challenge_until_;
  std::chrono::steady_clock::time_point asked_;
  /// When it joined its side's guild, and whether it's left the camp for the
  /// charge, which it does once.
  std::optional<std::chrono::steady_clock::time_point> joined_;
  bool charged_ = false;
  /// Whether it goes to Campus Martius while it's open, to fight there, and
  /// its number, which picks the standard it goes for there.
  bool campus_ = false;
  bool stroll_ = false;
  bool still_ = false;
  uint32_t number_ = 0;
  /// Whether it's sworn to its faction, or given up, as its herald isn't
  /// where they stand, and which that is, by its id.
  bool swore_ = false;
  uint32_t faction_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_BOT_H_
