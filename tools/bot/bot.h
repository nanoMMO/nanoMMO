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
#include "common/terrain/terrain.h"
#include "tools/bot/campus.h"
#include "tools/bot/crowd.h"
#include "tools/bot/escort.h"
#include "tools/bot/follow.h"
#include "tools/bot/gather.h"
#include "tools/bot/outing.h"
#include "tools/bot/quests.h"
#include "tools/bot/wander.h"
#include "tools/bot/war.h"

namespace nanommo {

class Bot {
 public:
  /// side sends the bot to a guild war, campus to Campus Martius.
  Bot(asio::io_context& io, asio::ssl::context& tls, uint32_t seed, bool udp,
      const Content& content, std::optional<Side> side = std::nullopt,
      bool campus = false);

  Bot(const Bot&) = delete;
  Bot& operator=(const Bot&) = delete;

  void Start(const asio::ip::tcp::resolver::results_type& server,
             const std::string& token);

  bool connected() const { return connected_; }

  /// Set once the world hands its players over.
  const std::optional<protocol::Move>& move() const { return move_; }

  void Leave();

  const std::vector<int64_t>& newest() const { return newest_; }

  /// Walks around the town without quests, fights or gates.
  void set_stroll(bool stroll) { stroll_ = stroll; }

  void set_still(bool still) { still_ = still; }

  /// Sends input once, on top of the held keys. Ignored while disconnected.
  void Act(const protocol::Input& input);
  /// Strokes its pet in a moment, if it has one and stands.
  void PetSoon();

  /// Follow, Hunt and Challenge apply to bots with set_stroll.
  void Follow(std::string name, std::chrono::steady_clock::time_point until);

  /// From then on the bot goes about the land in turns, see Follows(). With a
  /// share of 1 it always follows.
  void Roam(float share, std::chrono::steady_clock::time_point from);

  void Hunt(std::chrono::steady_clock::time_point until);

  void Challenge(std::string name, std::chrono::steady_clock::time_point until);

  protocol::Sky sky() const { return parts_.world().sky(); }

  const std::vector<uint32_t>& skills() const { return skills_; }

  const std::string& name() const { return name_; }

  const protocol::Guild& guild() const { return guild_; }

  /// Guild whose invitation the bot accepts.
  void set_joins(std::string guild) { joins_ = std::move(guild); }

  std::chrono::steady_clock::duration lost() const;

  uint32_t land() const { return land_; }

  /// While a battle calls, which keeps it from following.
  bool marches() const { return campus_ && Calls(parts_.battle()); }

  /// See Muster() in campus.h.
  std::optional<Place> Called() const;

  /// Whether a mount with wings is in the saddle's slot.
  bool winged() const;

  /// Stands still and takes that item from the ground beside it, where the
  /// town's keeper drops it, then equips it. Gives up at `until`.
  void Fetch(uint32_t item, std::chrono::steady_clock::time_point until);
  bool fetches() const { return fetched_ != 0; }
  /// Stacks in the bag.
  uint32_t Holds(uint32_t item) const;

  /// For FillWing().
  Candidate Flyer() const;
  void set_wing(std::optional<uint32_t> place) { wing_ = place; }

  const protocol::Inventory& bag() const { return bag_; }
  /// Whether the server has told what's in it.
  bool has_bag() const { return bag_.revision() != 0; }

  /// 0 if the player is out of sight or has no faction.
  uint32_t SeenFaction(std::string_view name) const;
  bool Sees(std::string_view name) const;

 private:
  void Greet(const std::string& token, const std::string& host,
             std::error_code error);
  void Read();
  void HelloOverUdp();
  void ReceiveOverUdp();
  void Receive(std::string_view bytes);
  /// Decides what to do until the next call.
  void Wander();
  /// Answers an invitation or a proposed war, or signs up for one.
  void AnswerGuild();
  /// Goes to a guild war or a battle of the factions. False without one.
  bool Fight();
  /// Once the side is complete, or after kMuster if some can't log in.
  bool Charges(const Side& side);
  /// Sets the trip, with the errand at its end, unless there is one already.
  void Plan();
  std::optional<Errand> ChooseErrand();
  /// Sends the next input of the trip or of the rest after it.
  void GoOn();
  /// The input at the end of an errand's trip.
  protocol::Input DoErrand(const Errand& errand);
  /// Ends a trip, with a word to the storyteller or to the chat at times.
  protocol::Input Rest(std::optional<uint32_t> through);
  protocol::Input StandAbout();
  void WalkTheLobby();
  void Stroll();
  void GoToWar(const protocol::World& seen);
  void Beside(const protocol::Player& them);
  /// False during a guild war or a faction battle, which need all followers.
  bool GoesAbout(std::chrono::steady_clock::time_point now) const;
  void GoAbout();
  /// Asks for a path once the last one ended. False after a few in vain.
  bool WalkUp(Place place);
  void Attack(uint32_t monster);
  /// Rides and flies beside the followed player, see Escort. Once per tick.
  /// Returns whether to send a request to get on or off.
  bool Accompany(std::chrono::steady_clock::time_point now);
  void TakeWhatLies();
  /// The own player, or nullptr before the first snapshot.
  const protocol::Player* me() const;
  /// With a probability of kUseASkill.
  void UseASkill(protocol::Input& input);
  void Send(const protocol::Input& input);
  /// Emote to show now, or 0. Without `others` it's the one for the pet alone.
  uint32_t Gesture(bool others, std::chrono::steady_clock::time_point now);
  void KeepDry(protocol::Input& keys) const;
  /// Repeats the held keys at 20 Hz, with the ack of the newest snapshot.
  void Tick();
  void Write(std::string frame);
  /// Holds the key until the next press.
  void Jump();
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
  /// The front is being written.
  std::deque<std::string> outbox_;
  protocol::Input keys_;
  std::string name_;
  uint32_t you_ = 0;
  float x_ = 0.0f;
  float z_ = 0.0f;
  int storey_ = 0;
  Coordinate height_;
  /// Ticks until the next look for something to jump.
  int look_ = 0;
  /// Ticks that a rider still holds the jump key.
  int hold_ = 0;
  uint32_t land_ = 0;
  /// Shared by the bots in the land.
  const Terrain* terrain_ = nullptr;
  std::optional<Trip> trip_;
  int stay_ = 0;
  uint32_t hunting_ = 0;
  std::optional<protocol::Npc> storyteller_;
  std::vector<uint32_t> skills_;
  int health_ = 0;
  int max_health_ = 0;
  /// Player id of the rival, or 0.
  uint32_t enemy_ = 0;
  bool dead_ = false;
  bool can_respawn_ = false;
  bool stepping_out_ = false;
  bool asked_in_ = false;
  std::string joins_;
  /// Guild that proposed a war to the bot's guild.
  std::string asked_to_war_;
  protocol::Inventory bag_;
  Gathering gathering_;
  std::chrono::steady_clock::time_point drank_;
  Parts parts_;
  protocol::Quests quests_;
  protocol::Duel duel_;
  std::optional<Errand> errand_;
  std::optional<protocol::Move> move_;
  std::optional<Side> side_;
  protocol::Guild guild_;
  protocol::Party party_;
  std::size_t recruit_ = 0;
  std::string following_;
  std::chrono::steady_clock::time_point follow_until_;
  uint32_t followed_ = 0;
  Place last_seen_;
  uint32_t last_land_ = 0;
  Follower crowd_;
  Escort escort_;
  /// Place in the wing of those who fly along.
  std::optional<uint32_t> wing_;
  /// Item to take from the ground, or 0.
  uint32_t fetched_ = 0;
  std::chrono::steady_clock::time_point fetch_until_;
  bool made_room_ = false;
  /// Tick() takes the keys from crowd_, or from looking_.
  bool beside_ = false;
  bool looks_ = false;
  bool walking_up_ = false;
  /// The current trip leads to the storyteller.
  bool asking_ = false;
  float share_ = 1.0f;
  Turning looking_;
  Gestures gestures_;
  /// The followed player strokes a pet.
  bool they_pet_ = false;
  std::chrono::steady_clock::time_point sat_;
  std::chrono::steady_clock::time_point walked_;
  std::chrono::steady_clock::time_point by_path_until_;
  std::chrono::steady_clock::time_point roams_from_;
  /// While the bot goes about.
  std::optional<Outing> outing_;
  std::size_t stop_ = 0;
  uint32_t outings_ = 0;
  std::optional<std::chrono::steady_clock::time_point> arrived_;
  int tries_ = 0;
  uint32_t prey_ = 0;
  std::chrono::steady_clock::time_point prey_until_;
  /// The end of the way back to the followed player.
  std::optional<std::chrono::steady_clock::time_point> back_until_;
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
  /// Also true after the herald couldn't be found.
  bool swore_ = false;
  uint32_t faction_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_BOT_H_
