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
  /// `side` sends it to war, and `campus` to fight in Campus Martius.
  Bot(asio::io_context& io, asio::ssl::context& tls, uint32_t seed, bool udp,
      const Content& content, std::optional<Side> side = std::nullopt,
      bool campus = false);

  Bot(const Bot&) = delete;
  Bot& operator=(const Bot&) = delete;

  void Start(const asio::ip::tcp::resolver::results_type& server,
             const std::string& token);

  bool connected() const { return connected_; }

  /// Where its world sent it, once the world hands its players over.
  const std::optional<protocol::Move>& move() const { return move_; }

  void Leave();

  const std::vector<int64_t>& newest() const { return newest_; }

  /// Walks round the town without quests, fights or gates, as a visitor does.
  void set_stroll(bool stroll) { stroll_ = stroll; }

  void set_still(bool still) { still_ = still; }

  /// Sends `input` once, on top of the keys it holds, if it's connected.
  void Act(const protocol::Input& input);

  /// For a bot that strolls, as Hunt and Challenge are.
  void Follow(std::string name, std::chrono::steady_clock::time_point until);

  void Hunt(std::chrono::steady_clock::time_point until);

  void Challenge(std::string name, std::chrono::steady_clock::time_point until);

  protocol::Sky sky() const { return parts_.world().sky(); }

  const std::vector<uint32_t>& skills() const { return skills_; }

  const std::string& name() const { return name_; }

  const protocol::Guild& guild() const { return guild_; }

  /// The name of the guild whose invitation it accepts.
  void set_joins(std::string guild) { joins_ = std::move(guild); }

  std::chrono::steady_clock::duration lost() const;

  /// The faction of a player in sight, or 0.
  uint32_t SeenFaction(std::string_view name) const;

 private:
  void Greet(const std::string& token, const std::string& host,
             std::error_code error);
  void Read();
  void HelloOverUdp();
  void ReceiveOverUdp();
  void Receive(std::string_view bytes);
  void Wander();
  void Stroll();
  /// One time in four, at random.
  void UseASkill(protocol::Input& input);
  void Send(const protocol::Input& input);
  /// Sends the keys again, with the newest world it has whole.
  void Tick();
  void Write(std::string frame);
  void WanderIn(std::chrono::milliseconds wait);
  void Stop();

  TlsStream stream_;
  asio::ip::udp::socket udp_socket_;
  asio::steady_timer timer_;
  asio::steady_timer hello_timer_;
  asio::steady_timer tick_timer_;
  std::mt19937 random_;
  bool udp_;
  bool udp_worlds_ = false;
  bool connected_ = false;
  const Content& content_;
  std::string token_;
  std::array<char, 65536> buffer_;
  std::array<char, 2048> datagram_;
  FrameReader reader_;
  std::vector<int64_t> newest_;
  /// The first is the one being written.
  std::deque<std::string> outbox_;
  protocol::Input keys_;
  std::string name_;
  float x_ = 0.0f;
  float z_ = 0.0f;
  uint32_t land_ = 0;
  std::optional<Trip> trip_;
  int stay_ = 0;
  uint32_t hunting_ = 0;
  std::optional<protocol::Npc> storyteller_;
  /// Whether the trip's to the storyteller.
  bool asking_ = false;
  std::vector<uint32_t> skills_;
  int health_ = 0;
  int max_health_ = 0;
  /// The rival it's after, by id.
  uint32_t enemy_ = 0;
  bool dead_ = false;
  bool can_respawn_ = false;
  bool stepping_out_ = false;
  bool asked_in_ = false;
  std::string joins_;
  /// The guild that asked ours to war, for its leader to say yes.
  std::string asked_to_war_;
  protocol::Inventory bag_;
  std::chrono::steady_clock::time_point drank_;
  Parts parts_;
  protocol::Quests quests_;
  std::optional<Errand> errand_;
  std::optional<protocol::Move> move_;
  std::optional<Side> side_;
  protocol::Guild guild_;
  std::size_t recruit_ = 0;
  std::string following_;
  std::chrono::steady_clock::time_point follow_until_;
  uint32_t followed_ = 0;
  KeepingUp keeping_up_;
  /// Beside the player it follows, while its keys take it there.
  std::optional<Place> place_;
  bool they_run_ = false;
  bool walking_up_ = false;
  std::chrono::steady_clock::time_point walked_;
  Assist assist_;
  std::optional<std::chrono::steady_clock::time_point> lost_since_;
  std::chrono::steady_clock::time_point hunt_until_;
  std::string challenging_;
  std::chrono::steady_clock::time_point challenge_until_;
  std::chrono::steady_clock::time_point asked_;
  std::optional<std::chrono::steady_clock::time_point> joined_;
  bool charged_ = false;
  bool campus_ = false;
  bool stroll_ = false;
  bool still_ = false;
  uint32_t number_ = 0;
  /// Or it has given up, as its herald wasn't there.
  bool swore_ = false;
  uint32_t faction_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_BOT_H_
