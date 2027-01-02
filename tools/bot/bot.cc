#include "tools/bot/bot.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/strings/str_join.h"
#include "asio/buffer.hpp"
#include "asio/connect.hpp"
#include "asio/error.hpp"
#include "asio/ssl/stream_base.hpp"
#include "asio/write.hpp"

#include "common/content/continent.h"
#include "common/content/grip.h"
#include "common/content/seats.h"
#include "common/content/world.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/places.h"
#include "common/protocol/positions.h"
#include "common/terrain/ground.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "tools/bot/bag.h"
#include "tools/bot/campus.h"
#include "tools/bot/factions.h"

namespace nanommo {

namespace {

constexpr std::array<const char*, 6> kLines = {
    "hi all",
    "anyone up for the Ashlands?",
    "careful, spiders over here",
    "nice view from up here",
    "where is everyone going?",
    "brb",
};

// In the vocabulary of the storyteller's model.
constexpr std::array<const char*, 12> kWords = {
    "sword",  "gate",   "skeleton", "meadow", "ash",    "knight",
    "dragon", "castle", "forest",   "river",  "island", "gold",
};

constexpr double kAskForAStory = 0.125;

constexpr double kUseASkill = 0.25;

// Per decision of a fight, within that many meters of the edge of the target.
constexpr double kStepAside = 0.2;
constexpr float kInTheBout = 3.0f;
constexpr auto kOfAStep = std::chrono::milliseconds(400);

// Per decision of a stroll in town, about once a second.
constexpr double kJumpForFun = 0.02;

// In ticks.
constexpr int kLooks = 4;
constexpr int kAfterAJump = 30;
// Up to the top of a jump, where a held key opens a mount's wings.
constexpr int kHoldOnAMount = 5;

// Interval of the steps of Fetch(), and the wait of one that hangs in the air.
constexpr std::chrono::milliseconds kReachOut{700};
constexpr auto kHangs = std::chrono::minutes(1);

// Interval of the looks at a followed player, and once the bot stands.
constexpr std::chrono::milliseconds kHeel{200};
constexpr std::chrono::milliseconds kAtEase{400};
constexpr auto kWalkAgain = std::chrono::seconds(1);
constexpr auto kMarchAgain = std::chrono::seconds(4);
// Meters. Hysteresis for walk_to, which finds a path, against direct keys.
constexpr float kFarBehind = 14.0f;
constexpr float kNearBehind = 8.0f;
// Meters closer to another land that make a new count of the tries for a path.
constexpr float kOnTheWay = 20.0f;
// Time on a path for a bot whose keys lead into something.
constexpr auto kByPath = std::chrono::seconds(3);
// This many of those who follow fight the same monster. The others take the
// ones within kBesides meters.
constexpr uint32_t kFighters = 12;
constexpr float kBesides = 10.0f;
constexpr auto kSitAgain = std::chrono::seconds(90);
// How long a trade can rest before a bot cancels it, and how long a bot
// follows who asked it into a party.
constexpr auto kPatience = std::chrono::seconds(60);
constexpr auto kInCompany = std::chrono::minutes(10);

// Of a bot that goes about. Meters.
constexpr float kPrey = 16.0f;
constexpr float kOnTheGrounds = 25.0f;
constexpr float kAtTheStop = 0.7f;
constexpr float kAtTheCorner = 0.9f;
constexpr int kMostTries = 4;
constexpr auto kGiveUpOnPrey = std::chrono::seconds(25);
constexpr auto kWayBack = std::chrono::seconds(50);
// Meters per second that a way back over the lands takes at the least.
constexpr float kHomeward = 6.0f;
// Outings of a turn never reach the next turn's.
constexpr uint32_t kMostOutings = 32;

// Same as the potion's cooldown on the server.
constexpr std::chrono::seconds kDrinkEvery{10};

// Meters. NPCs hear players within 4 m.
constexpr float kSwing = 6.0f;
constexpr float kTalk = 3.0f;
constexpr float kBeside = 1.5f;
// Maximum wait at the camp for the rest of the side.
constexpr auto kMuster = std::chrono::seconds(90);

// Meters from the town's center, past the wall.
constexpr float kHuntReach = 60.0f;

// Time for the previous message to go out.
constexpr std::chrono::milliseconds kRethink{100};

const items::Mount* WingedMount(const Content& content, uint32_t item) {
  const auto found = content.items.by_id.find(item);
  return found != content.items.by_id.end() && found->second.mount().has_wings()
             ? &found->second.mount()
             : nullptr;
}

bool HasPet(const Content& content, const protocol::Player& player) {
  return std::ranges::any_of(player.wearing(), [&content](uint32_t item) {
    const auto found = content.items.by_id.find(item);
    return found != content.items.by_id.end() &&
           found->second.equip().slot() == items::SLOT_PET;
  });
}

bool RidesOnWings(const Content& content, const protocol::Player& player) {
  return std::ranges::any_of(player.wearing(), [&content](uint32_t item) {
    return WingedMount(content, item) != nullptr;
  });
}

std::string RandomWords(std::mt19937& random) {
  std::vector<const char*> words;
  std::ranges::sample(kWords, std::back_inserter(words), 3, random);
  return absl::StrJoin(words, " ");
}

struct KeptGround {
  std::vector<Terrain> tiles;
  std::optional<WorldGround> ground;
};

// Built once per land, or for a whole joined world, and kept for all bots of
// the process. `seed` is the land's.
const WorldGround& GroundFor(const world::World& world, uint32_t land,
                             uint32_t seed, bool joined) {
  constexpr int kJoined = -1;
  static auto* const kGrounds = new std::map<int, KeptGround>();
  KeptGround& kept = (*kGrounds)[joined ? kJoined : static_cast<int>(land)];
  if (!kept.ground) {
    if (joined) {
      kept.tiles = JoinedTerrainsOf(world, seed - Lands()[land].seed);
    } else {
      kept.tiles.emplace_back(seed, ShapeOf(world, static_cast<int>(land)));
    }
    kept.ground.emplace(std::span<const Terrain>(kept.tiles));
  }
  return *kept.ground;
}

const Sights& SightsFor(const world::World& world, uint32_t land,
                        const Terrain& terrain) {
  static auto* const kSights = new std::map<uint32_t, Sights>();
  const auto known = kSights->find(land);
  return known != kSights->end()
             ? known->second
             : kSights
                   ->emplace(
                       land,
                       SightsOf(LandAt(LandOf(world, static_cast<int>(land)),
                                       terrain.middle()),
                                terrain))
                   .first->second;
}

// Built once per land for all bots of the process.
const std::vector<Seat>& SeatsFor(const world::World& world, uint32_t land) {
  static auto* const kSeats = new std::map<uint32_t, std::vector<Seat>>();
  const auto [found, made] = kSeats->try_emplace(land);
  if (made) {
    const auto index = static_cast<int>(land);
    found->second = SeatsOf(LandAt(LandOf(world, index), Lands()[land].middle));
  }
  return found->second;
}

}  // namespace

Bot::Bot(asio::io_context& io, asio::ssl::context& tls, uint32_t seed, bool udp,
         const Content& content, std::optional<Side> side, bool campus)
    : stream_(io, tls),
      udp_socket_(io),
      timer_(io),
      hello_timer_(io),
      tick_timer_(io),
      random_(seed),
      udp_(udp),
      content_(content),
      prices_(Prices(content.npcs)),
      side_(std::move(side)),
      crowd_(seed),
      escort_(seed),
      gestures_(seed),
      campus_(campus),
      number_(seed),
      faction_(FactionFor(content, seed)) {}

void Bot::Start(const asio::ip::tcp::resolver::results_type& server,
                const std::string& token) {
  // The resolver keeps the requested name, which the certificate has to match.
  const std::string host = server.begin()->host_name();
  if (const absl::Status expected = ExpectName(stream_, host); !expected.ok()) {
    std::cerr << "nanommo bot: " << expected.message() << '\n';
    return;
  }
  asio::async_connect(
      stream_.lowest_layer(), server,
      [this, token, host](std::error_code error, const auto&) {
        if (error) {
          std::cerr << "nanommo bot: couldn't connect: " << error.message()
                    << '\n';
          return;
        }
        std::error_code ignored;
        stream_.lowest_layer().set_option(asio::ip::tcp::no_delay(true),
                                          ignored);
        stream_.async_handshake(asio::ssl::stream_base::client,
                                [this, token, host](std::error_code error) {
                                  Greet(token, host, error);
                                });
      });
}

void Bot::Greet(const std::string& token, const std::string& host,
                std::error_code error) {
  if (error) {
    std::cerr << "nanommo bot: couldn't shake hands: "
              << HandshakeError(stream_, host, error) << '\n';
    return;
  }
  // Blocking is fine, since a Hello fits in the socket buffer.
  protocol::Hello hello;
  hello.set_token(token);
  hello.set_changes(true);
  hello.set_drops(true);
  asio::write(stream_, asio::buffer(Frame(hello)), error);
  if (error) {
    return;
  }
  connected_ = true;
  Read();
  Wander();
  Tick();
  if (udp_) {
    const asio::ip::tcp::endpoint server =
        stream_.lowest_layer().remote_endpoint(error);
    if (!error) {
      udp_socket_.connect({server.address(), server.port()}, error);
    }
    if (!error) {
      token_ = token;
      HelloOverUdp();
      ReceiveOverUdp();
    }
  }
}

// Keep reading, or the server's writes back up.
void Bot::Read() {
  stream_.async_read_some(asio::buffer(buffer_),
                          [this](std::error_code error, std::size_t size) {
                            if (error) {
                              Stop();
                              return;
                            }
                            reader_.Append({buffer_.data(), size});
                            while (const auto message = reader_.Next()) {
                              Receive(*message);
                            }
                            if (!reader_.status().ok()) {
                              Stop();
                              return;
                            }
                            Read();
                          });
}

void Bot::HelloOverUdp() {
  if (!connected_ || udp_worlds_) {
    return;
  }
  protocol::Hello hello;
  hello.set_token(token_);
  std::error_code ignored;
  udp_socket_.send(asio::buffer(hello.SerializeAsString()), 0, ignored);
  hello_timer_.expires_after(std::chrono::milliseconds(250));
  hello_timer_.async_wait([this](std::error_code error) {
    if (!error) {
      HelloOverUdp();
    }
  });
}

void Bot::ReceiveOverUdp() {
  udp_socket_.async_receive(
      asio::buffer(datagram_), [this](std::error_code error, std::size_t size) {
        if (!connected_ || error == asio::error::operation_aborted) {
          return;
        }
        if (!error) {
          udp_worlds_ = true;
          Receive({datagram_.data(), size});
        }
        ReceiveOverUdp();
      });
}

void Bot::Receive(std::string_view bytes) {
  protocol::World world;
  if (!world.ParseFromArray(bytes.data(), static_cast<int>(bytes.size()))) {
    return;
  }
  Hear(world);
  // Messages without a land, which would parse as land 0, the Meadows.
  if (!world.chat().empty() || !world.events().empty() || TakeNews(world)) {
    return;
  }
  parts_.Add(world);
  you_ = world.you();
  ForgetTheDead(world);
  const uint32_t parts = std::max(world.parts(), 1u);
  newest_.resize(parts);
  if (world.part() < parts) {
    newest_[world.part()] = std::max(newest_[world.part()], world.sent());
  }
  if (const auto them = parts_.players().find(followed_);
      beside_ && them != parts_.players().end()) {
    crowd_.Track(them->second);
  }
  TakeMe(world);
  skills_ = {world.skills().begin(), world.skills().end()};
  StepOutOfHarm();
  ChangeLand(world);
  for (const protocol::Npc& npc : world.npcs()) {
    if (npc.tells_stories()) {
      storyteller_ = npc;
    }
  }
}

void Bot::Hear(const protocol::World& world) {
  const auto now = std::chrono::steady_clock::now();
  for (const protocol::Event& event : world.events()) {
    if (followed_ == 0 || event.player() != followed_) {
      continue;
    }
    if (event.kind() == protocol::EVENT_HIT && event.monster() != 0) {
      assist_.Hit(event.monster(), now);
    } else if (event.kind() == protocol::EVENT_HURT) {
      assist_.Hurt(now);
    }
  }
  for (const protocol::Chat& line : world.chat()) {
    if (std::string name = AsksToTrade(line); !name.empty()) {
      trader_ = std::move(name);
    }
    if (std::string guild = AsksToWar(line);
        !joins_.empty() && !guild.empty()) {
      asked_to_war_ = std::move(guild);
    }
  }
}

bool Bot::TakeNews(const protocol::World& world) {
  if (world.has_move()) {
    move_ = world.move();
  } else if (world.has_inventory()) {
    bag_ = world.inventory();
  } else if (world.has_quests()) {
    quests_ = world.quests();
  } else if (world.has_guild()) {
    guild_ = world.guild();
  } else if (world.has_invite()) {
    const std::string& guild = world.invite().guild();
    asked_in_ = (side_ && guild == side_->guild) ||
                (!joins_.empty() && guild == joins_);
  } else if (world.has_duel()) {
    duel_ = world.duel();
  } else if (world.has_party()) {
    party_ = world.party();
  } else if (world.has_trade()) {
    trade_ = world.trade();
    trading_until_ = std::chrono::steady_clock::now() + kPatience;
  } else if (world.has_drops()) {
    gathering_.Take(world.drops(), std::chrono::steady_clock::now());
  } else {
    return world.has_friends();
  }
  return true;
}

void Bot::ForgetTheDead(const protocol::World& world) {
  if (hunting_ != 0 && Dead(world, hunting_)) {
    hunting_ = 0;
    WanderIn(kRethink);
  }
  if (enemy_ != 0 &&
      std::ranges::any_of(world.players(),
                          [this](const protocol::Player& player) {
                            return player.id() == enemy_ &&
                                   player.motion() == protocol::MOTION_DEAD;
                          })) {
    enemy_ = 0;
    WanderIn(kRethink);
  }
}

void Bot::TakeMe(const protocol::World& world) {
  const auto own =
      std::ranges::find(world.players(), world.you(), &protocol::Player::id);
  if (own == world.players().end()) {
    return;
  }
  const Position at = PositionIn(world, *own);
  x_ = at.x.metres();
  z_ = at.z.metres();
  storey_ = at.storey;
  height_ = at.height;
  dead_ = own->motion() == protocol::MOTION_DEAD;
  if (!own->name().empty()) {
    name_ = own->name();
  }
  can_respawn_ = dead_ && world.respawn() == 0;
  health_ = static_cast<int>(own->health());
  // Sent once per second.
  if (own->max_health() != 0) {
    max_health_ = static_cast<int>(own->max_health());
  }
}

void Bot::StepOutOfHarm() {
  std::optional<protocol::Input> out;
  if (!dead_ && !escort_.flies()) {
    out = StepOut(content_.monsters, parts_.monsters(), x_, z_);
    if (!out) {
      out = StepOut(parts_.blights(), x_, z_);
    }
  }
  const bool already = std::exchange(stepping_out_, out.has_value());
  if (!out) {
    return;
  }
  if (!already) {
    hunting_ = 0;
    trip_.reset();
    errand_.reset();
    const float yaw = std::atan2(out->x(), out->z());
    if (ground_ != nullptr &&
        dashing_.Escapes(*ground_, {.x = x_, .z = z_, .storey = storey_}, yaw,
                         std::chrono::steady_clock::now(), random_)) {
      Dash(yaw);
    }
    Send(*out);
  }
  WanderIn(kRethink);
}

void Bot::ChangeLand(const protocol::World& world) {
  if (world.joined() && !LandsAreJoined()) {
    // Stays for the battles, whose server says otherwise, as their land is the
    // same in both.
    JoinLands(true);
  }
  if (world.land() != land_ && world.land() < Lands().size()) {
    land_ = world.land();
    // Over a seam they go on with what they do.
    if (!world.joined() || !together_) {
      trip_.reset();
      journey_.reset();
      storyteller_.reset();
      asking_ = false;
      errand_.reset();
      crowd_.Leave();
      escort_.Reset();
      outing_.reset();
    }
  }
  together_ = world.joined();
  if ((terrain_ == nullptr || terrain_->seed() != world.seed()) &&
      world.seed() != 0 && world.land() < Lands().size()) {
    ground_ = &GroundFor(content_.world, world.land(), world.seed(), together_);
    const int land = static_cast<int>(world.land());
    terrain_ = &ground_->Of(land);
    fires_ = CampfiresOf(content_.world, land, *terrain_);
  }
}

void Bot::Wander() {
  beside_ = false;
  looks_ = false;
  hunting_ = 0;
  enemy_ = 0;
  AnswerGuild();
  if (dead_ || still_) {
    if (dead_ && can_respawn_) {
      protocol::Input respawn;
      respawn.set_respawn(true);
      Send(respawn);
    }
    WanderIn(std::chrono::seconds(1));
    return;
  }
  if (AnswerPeople()) {
    WanderIn(std::chrono::milliseconds(500));
    return;
  }
  if (escort_.flies()) {
    // Tick() steers. The crowd's places are out of date after the landing.
    crowd_.Leave();
    walking_up_ = false;
    outing_.reset();
    trip_.reset();
    WanderIn(kHeel);
    return;
  }
  if (fetches()) {
    TakeWhatLies();
    return;
  }
  const bool hunting = std::chrono::steady_clock::now() < hunt_until_;
  const bool to_battle =
      campus_ && (Lands()[land_].battle || Calls(parts_.battle()));
  if (stroll_ && !hunting && !to_battle) {
    Stroll();
    return;
  }
  if (Fight()) {
    return;
  }
  Plan();
  GoOn();
}

bool Bot::EarningGuildFee() const {
  return side_ && NeedsFoundingGold(*side_, guild_, bag_.gold(),
                                    content_.guilds.founding_gold());
}

void Bot::AnswerGuild() {
  std::optional<protocol::GuildAction> action;
  if (asked_in_) {
    asked_in_ = false;
    action.emplace().set_accept(true);
  } else if (!asked_to_war_.empty()) {
    if (guild_.rank() == protocol::RANK_LEADER) {
      action.emplace().set_war(asked_to_war_);
    }
    asked_to_war_.clear();
  } else if (side_ && !EarningGuildFee()) {
    action = Enlist(*side_, guild_, recruit_);
  }
  if (action) {
    protocol::Input keys = keys_;
    *keys.mutable_guild() = *action;
    Send(keys);
  }
}

bool Bot::AnswerPeople() {
  protocol::Input input;
  if (!party_.invited_by().empty()) {
    input.mutable_party()->set_accept(true);
    if (stroll_ && following_.empty()) {
      Follow(party_.invited_by(),
             std::chrono::steady_clock::now() + kInCompany);
    }
    party_.clear_invited_by();
    Send(input);
    return false;
  }
  if (const std::string trader = std::exchange(trader_, {}); !trader.empty()) {
    input.mutable_trade()->set_ask(trader);
    Send(input);
    return true;
  }
  if (trade_.partner().empty()) {
    return false;
  }
  if (std::chrono::steady_clock::now() >= trading_until_) {
    input.mutable_trade()->set_cancel(true);
  } else if (const std::optional<uint32_t> slot =
                 InTheWayOfTrade(bag_, trade_)) {
    *input.mutable_item()->mutable_destroy() = InBag(*slot);
  } else if (std::optional<protocol::TradeAction> action =
                 Barter(prices_, bag_, trade_)) {
    *input.mutable_trade() = *std::move(action);
  }
  Send(input);
  return true;
}

bool Bot::Charges(const Side& side) {
  const auto now = std::chrono::steady_clock::now();
  const bool in = guild_.name() == side.guild;
  if (in && !joined_) {
    joined_ = now;
  }
  return (in && guild_.members_size() >= side.size) ||
         (joined_ && now - *joined_ >= kMuster);
}

bool Bot::Fight() {
  if (side_ && !charged_ && !EarningGuildFee()) {
    const Side& side = *side_;
    charged_ = Charges(side);
    if (!charged_) {
      Trip camp{.to_x = side.camp_x, .to_z = side.camp_z, .there = 1.0f};
      Send(Travel(camp, x_, z_).value_or(protocol::Input()));
      WanderIn(std::chrono::seconds(1));
      return true;
    }
  }
  if (side_ && guild_.name() == side_->guild) {
    enemy_ = NearestEnemy(*side_, parts_.world(), x_, z_);
  }
  const bool fighting = campus_ && Lands()[land_].battle;
  if (fighting && parts_.battle().lobby() > 0) {
    WalkTheLobby();
    return true;
  }
  protocol::Input attack;
  std::optional<Ground> ground;
  if (fighting) {
    const protocol::World seen = parts_.world();
    const uint32_t faction = FactionOf(seen);
    enemy_ =
        Defends(number_) ? NearestRival(faction, seen, x_, z_, kDefend) : 0;
    ground = NextGround(content_, faction, seen, number_);
    const uint32_t boss =
        ground ? Objective(content_, faction, seen, *ground, x_, z_) : 0;
    const uint32_t small =
        NearestSmallGuardian(content_, faction, seen, x_, z_, kDefend);
    if (enemy_ == 0 && small != 0 && (Defends(number_) || boss == 0)) {
      attack.set_target(small);
    } else if (enemy_ == 0 && boss != 0) {
      attack.set_target(boss);
    } else if (enemy_ == 0) {
      enemy_ = NearestRival(faction, seen, x_, z_, kRival);
    }
  }
  if (enemy_ != 0) {
    attack.set_target_player(enemy_);
  }
  const auto now = std::chrono::steady_clock::now();
  if (enemy_ != 0 || attack.target() != 0) {
    walked_ = {};
    trip_.reset();
    errand_.reset();
    Engage(attack, std::chrono::seconds(1));
    return true;
  }
  if (fighting) {
    // walk_to finds the way through the canyons.
    if (ground && now - walked_ >= kMarchAgain) {
      protocol::Input march;
      *march.mutable_walk_to() = ToProtocol(ground->at);
      walked_ = now;
      Send(march);
    }
    WanderIn(std::chrono::seconds(1));
    return true;
  }
  return false;
}

std::optional<Errand> Bot::ChooseErrand() {
  const protocol::World seen = parts_.world();
  const int land = static_cast<int>(land_);
  std::optional<Errand> errand;
  if (!swore_ && !Sworn(seen)) {
    errand = Oath(content_, faction_, seen, land);
  }
  if (!errand && campus_) {
    errand = March(content_, seen, land);
  }
  if (!errand) {
    if (const std::optional<Place> loot =
            gathering_.Next(you_, {.x = x_, .z = z_, .storey = storey_})) {
      errand =
          Errand{.kind = Errand::Kind::kGather, .x = loot->x, .z = loot->z};
    }
  }
  return errand ? errand
                : NextErrand(content_, quests_, seen, x_, z_, random_(),
                             EarningGuildFee());
}

void Bot::Plan() {
  // A march comes before quests and rests.
  if (marches() && (!errand_ || errand_->kind != Errand::Kind::kMarch) &&
      March(content_, parts_.world(), static_cast<int>(land_))) {
    trip_.reset();
    journey_.reset();
    errand_.reset();
    stay_ = 0;
  }
  if (trip_ || journey_ || stay_ != 0) {
    return;
  }
  errand_ = ChooseErrand();
  if (errand_) {
    trip_ = Trip{.to_x = errand_->x,
                 .to_z = errand_->z,
                 .there = errand_->kind == Errand::Kind::kHunt     ? kSwing
                          : errand_->kind == Errand::Kind::kGather ? kBeside
                                                                   : kTalk};
    return;
  }
  const Place& center = Lands()[land_].middle;
  const bool local = stroll_ || EarningGuildFee();
  if (!local) {
    journey_ = NextLand(random_, static_cast<int>(land_));
  }
  if (journey_) {
    SetOutFor(*journey_);
    return;
  }
  const std::set<std::string> flags(quests_.flags().begin(),
                                    quests_.flags().end());
  asking_ = storyteller_ && std::bernoulli_distribution(kAskForAStory)(random_);
  trip_ = asking_ ? Trip{.to_x = storyteller_->drawn_x(),
                         .to_z = storyteller_->drawn_z()}
          : local
              ? NearTrip(random_, kHuntReach, center)
              : RandomTrip(random_,
                           RandomGate(random_, static_cast<int>(land_), flags),
                           center);
}

void Bot::GoOn() {
  if (journey_) {
    if (Journey()) {
      WanderIn(std::chrono::milliseconds(500));
      return;
    }
    journey_.reset();
  }
  std::optional<protocol::Input> input;
  if (trip_) {
    input = Travel(*trip_, x_, z_);
    if (!input && errand_) {
      // Travel also ends when stuck, at the sea or a lake.
      if (std::hypot(trip_->to_x - x_, trip_->to_z - z_) < trip_->there) {
        input = DoErrand(*errand_);
      } else {
        stay_ = std::uniform_int_distribution<int>(5, 15)(random_);
      }
      trip_.reset();
      errand_.reset();
    } else if (!input) {
      input = Rest(trip_->through);
    }
  }
  if (!input) {
    input = StandAbout();
  }
  // Generates saves and bag updates on the servers.
  const auto now = std::chrono::steady_clock::now();
  if (const std::optional<protocol::ItemAction> item =
          Tend(content_.items, bag_, health_, max_health_,
               now - drank_ >= kDrinkEvery)) {
    *input->mutable_item() = *item;
    if (item->has_use()) {
      drank_ = now;
    }
  }
  Send(*input);
  WanderIn(trip_ ? std::chrono::seconds(1) : RandomHold(random_));
}

protocol::Input Bot::DoErrand(const Errand& errand) {
  protocol::Input input;
  switch (errand.kind) {
    case Errand::Kind::kHunt:
      input.set_attack(true);
      // Attack the chosen monster, not the nearest.
      input.set_target(errand.monster);
      hunting_ = errand.monster;
      UseASkill(input);
      break;
    case Errand::Kind::kTake:
      *input.mutable_take() = errand.quest;
      break;
    case Errand::Kind::kHear:
      *input.mutable_hear() = errand.quest;
      break;
    case Errand::Kind::kSwear:
      // The herald may have come into view on the way.
      if (const std::optional<Errand> oath =
              errand.herald != 0 ? errand
                                 : Oath(content_, faction_, parts_.world(),
                                        static_cast<int>(land_));
          oath && oath->herald != 0) {
        input.set_enlist(oath->herald);
      }
      swore_ = true;
      break;
    case Errand::Kind::kMarch:
      if (const std::optional<Errand> march =
              errand.herald != 0
                  ? errand
                  : March(content_, parts_.world(), static_cast<int>(land_));
          march && march->herald != 0) {
        input.set_march(march->herald);
      }
      break;
    case Errand::Kind::kGather:  // Tick() asks for it.
    case Errand::Kind::kVisit:   // The world counts who comes near.
      break;
    case Errand::Kind::kTurnIn:
      *input.mutable_turn_in() = errand.quest;
      break;
  }
  return input;
}

protocol::Input Bot::Rest(std::optional<uint32_t> through) {
  trip_.reset();
  stay_ = std::uniform_int_distribution<int>(5, 15)(random_);
  std::string say;
  std::optional<protocol::Talk> talk;
  if (asking_ && storyteller_) {
    asking_ = false;
    talk.emplace();
    talk->set_npc(storyteller_->id());
    talk->set_words(RandomWords(random_));
  } else if (std::bernoulli_distribution(0.25)(random_)) {
    say = kLines[std::uniform_int_distribution<std::size_t>(
        0, kLines.size() - 1)(random_)];
  }
  protocol::Input input = StandAbout();
  input.set_say(say);
  if (through) {
    input.set_through(*through);
  }
  if (talk) {
    *input.mutable_talk() = *talk;
  }
  return input;
}

protocol::Input Bot::StandAbout() {
  --stay_;
  return RandomDirection(random_);
}

std::optional<Bout> Bot::BoutWith(const protocol::Input& input) const {
  Bout bout{.here = {.x = x_, .z = z_},
            .health = health_,
            .max_health = max_health_,
            .grip = GripOf(content_.items, bag_.worn())};
  if (const auto them = parts_.players().find(input.target_player());
      them != parts_.players().end()) {
    bout.foe = {.x = them->second.drawn_x(), .z = them->second.drawn_z()};
    return bout;
  }
  const auto monster = parts_.monsters().find(input.target());
  if (monster == parts_.monsters().end()) {
    return std::nullopt;
  }
  bout.foe = {.x = monster->second.drawn_x(), .z = monster->second.drawn_z()};
  if (const auto kind = content_.monsters.kinds.find(monster->second.kind());
      kind != content_.monsters.kinds.end()) {
    bout.girth = kind->second.fight().girth();
  }
  return bout;
}

void Bot::Engage(protocol::Input input, std::chrono::milliseconds wait) {
  input.set_attack(true);
  if (const std::optional<Bout> bout = BoutWith(input);
      bout && bout->Away() < kInTheBout &&
      std::bernoulli_distribution(kStepAside)(random_)) {
    Send(StepAround(*bout, you_ % 2 == 0 ? 1.0f : -1.0f));
    WanderIn(kOfAStep);
    return;
  }
  UseASkill(input);
  Send(input);
  WanderIn(wait);
}

void Bot::UseASkill(protocol::Input& input) {
  const std::optional<Bout> bout = BoutWith(input);
  if (bout && std::bernoulli_distribution(kUseASkill)(random_)) {
    input.set_skill(
        ChooseSkill(content_, skills_, parts_.cooldowns(), *bout, random_));
  }
}

void Bot::PetSoon() { gestures_.PetSoon(std::chrono::steady_clock::now()); }

uint32_t Bot::Gesture(bool others, std::chrono::steady_clock::time_point now) {
  const protocol::Player* self = me();
  const bool pet = self != nullptr && HasPet(content_, *self);
  const uint32_t strokes = pet ? gestures_.Pet(content_, now) : 0;
  if (strokes != 0 || !others) {
    return strokes;
  }
  return gestures_.Next(content_, parts_.players().size(), pet, now);
}

void Bot::Act(const protocol::Input& input) {
  if (!connected_) {
    return;
  }
  protocol::Input with = keys_;
  with.MergeFrom(input);
  Send(with);
}

void Bot::Follow(std::string name,
                 std::chrono::steady_clock::time_point until) {
  following_ = std::move(name);
  follow_until_ = until;
  followed_ = 0;
  crowd_.Leave();
  beside_ = false;
  walking_up_ = false;
  outing_.reset();
  back_until_.reset();
  assist_ = {};
  lost_since_.reset();
  trip_.reset();
  stay_ = 0;
}

void Bot::Roam(float share, std::chrono::steady_clock::time_point from) {
  share_ = share;
  roams_from_ = from;
}

std::optional<Place> Bot::Called() const {
  if (!campus_ || !connected_ || dead_) {
    return std::nullopt;
  }
  return Muster(content_, parts_.world(), static_cast<int>(land_), x_, z_,
                storey_);
}

uint32_t Bot::SeenFaction(std::string_view name) const {
  for (const auto& [id, player] : parts_.players()) {
    if (player.name() == name) {
      return player.faction();
    }
  }
  return 0;
}

bool Bot::Sees(std::string_view name) const {
  return std::ranges::any_of(parts_.players(), [name](const auto& other) {
    return other.second.name() == name;
  });
}

bool Bot::winged() const {
  const auto mount = bag_.worn().find(items::SLOT_MOUNT);
  return mount != bag_.worn().end() &&
         WingedMount(content_, mount->second.item()) != nullptr;
}

void Bot::Fetch(uint32_t item, std::chrono::steady_clock::time_point until) {
  fetched_ = item;
  fetch_until_ = until;
  made_room_ = false;
  crowd_.Leave();
  beside_ = false;
  looks_ = false;
  outing_.reset();
  trip_.reset();
  Send({});
  WanderIn(kReachOut);
}

uint32_t Bot::Holds(uint32_t item) const {
  return static_cast<uint32_t>(std::ranges::count_if(
      bag_.bag(),
      [item](const auto& slot) { return slot.second.item() == item; }));
}

void Bot::TakeWhatLies() {
  protocol::Input input;
  const auto now = std::chrono::steady_clock::now();
  const auto stack = std::ranges::find_if(bag_.bag(), [this](const auto& slot) {
    return slot.second.item() == fetched_;
  });
  if (winged() || now >= fetch_until_) {
    fetched_ = 0;
    if (made_room_) {
      input.mutable_item()->set_pick_up_all(true);
    }
  } else if (stack != bag_.bag().end()) {
    protocol::ItemMove& move = *input.mutable_item()->mutable_move();
    *move.mutable_from() = InBag(stack->first);
    *move.mutable_to() = Worn(items::SLOT_MOUNT);
  } else if (const uint32_t drop = gathering_.Lying(
                 fetched_, {.x = x_, .z = z_, .storey = storey_});
             drop != 0) {
    if (bag_.bag_size() >= static_cast<int>(kBagSlots) && !made_room_) {
      // Picked up again once the mount is in the mount slot.
      *input.mutable_item()->mutable_drop() = InBag(kBagSlots - 1);
      made_room_ = true;
    } else {
      input.mutable_item()->set_pick_up(drop);
    }
  }
  Send(input);
  WanderIn(kReachOut);
}

Candidate Bot::Flyer() const {
  Candidate flyer{.place = wing_};
  if (!connected_ || dead_ || !winged() || fetches() || followed_ == 0 ||
      terrain_ == nullptr || marches() || Lands()[land_].battle ||
      !guild_.war().enemy().empty()) {
    return flyer;
  }
  const auto them = parts_.players().find(followed_);
  if (them == parts_.players().end()) {
    // Out of sight for a moment.
    flyer.able = escort_.flies();
    return flyer;
  }
  const auto now = std::chrono::steady_clock::now();
  flyer.able = escort_.flies() || (!following_.empty() && now < follow_until_ &&
                                   now >= hunt_until_ && !GoesAbout(now) &&
                                   duel_.state() == protocol::DUEL_NONE &&
                                   !terrain_->InTown(x_, z_));
  flyer.away =
      std::hypot(them->second.drawn_x() - x_, them->second.drawn_z() - z_);
  return flyer;
}

bool Bot::Accompany(std::chrono::steady_clock::time_point now) {
  const protocol::Player* self = me();
  if (terrain_ == nullptr || self == nullptr || dead_ || !winged()) {
    if (escort_.flies()) {
      escort_.Reset();
      keys_.set_rise(0.0f);
      keys_.set_jump(false);
    }
    return false;
  }
  Escort::Sight sight{
      .terrain = *terrain_,
      .me = {.x = x_, .z = z_, .storey = storey_, .height = height_},
      .riding = RidesOnWings(content_, *self),
      .wings = parts_.air() && parts_.air()->wings(),
      .place = wing_};
  if (const items::Mount* mount =
          WingedMount(content_, bag_.worn().at(items::SLOT_MOUNT).item())) {
    sight.speed = mount->wings().ahead();
  }
  if (const auto them = parts_.players().find(followed_);
      them != parts_.players().end()) {
    sight.them = PositionOf(them->second);
    sight.they_ride = RidesOnWings(content_, them->second);
  }
  const bool flew = escort_.flies();
  const Escort::Orders orders = escort_.Step(sight, now);
  if (escort_.flies()) {
    keys_.set_x(orders.keys.x());
    keys_.set_z(orders.keys.z());
    keys_.set_run(true);
    keys_.set_rise(orders.keys.rise());
    keys_.set_jump(orders.keys.jump());
    keys_.set_jumps(keys_.jumps() + (orders.jumps ? 1 : 0));
    keys_.set_attack(false);
    keys_.set_target(0);
    keys_.set_target_player(0);
  } else if (flew) {
    protocol::Input presses;
    presses.set_jumps(keys_.jumps());
    presses.set_dashes(keys_.dashes());
    presses.set_dash_yaw(keys_.dash_yaw());
    keys_ = std::move(presses);
  } else if (sight.riding && --hold_ < 0) {
    keys_.set_jump(false);
  }
  return orders.keys.ride();
}

std::chrono::steady_clock::duration Bot::lost() const {
  const auto now = std::chrono::steady_clock::now();
  if (escort_.hangs()) {
    return kHangs;
  }
  if (fetches() || !lost_since_ || dead_ || following_.empty() ||
      now >= follow_until_ || now < hunt_until_) {
    return std::chrono::steady_clock::duration::zero();
  }
  return now - *lost_since_;
}

void Bot::Hunt(std::chrono::steady_clock::time_point until) {
  hunt_until_ = until;
  lost_since_.reset();
  trip_.reset();
  errand_.reset();
  stay_ = 0;
}

void Bot::Challenge(std::string name,
                    std::chrono::steady_clock::time_point until) {
  challenging_ = std::move(name);
  challenge_until_ = until;
  asked_ = {};
}

void Bot::WalkTheLobby() {
  errand_.reset();
  protocol::Input input;
  if (stay_ > 0) {
    --stay_;
  } else {
    if (!trip_) {
      const Place to =
          AroundTheLobby(content_.campus.lobby(), number_, x_, z_, random_);
      trip_ = Trip{.to_x = to.x, .to_z = to.z, .there = 1.0f};
    }
    if (const auto walk = Travel(*trip_, x_, z_)) {
      input = *walk;
      input.set_run(false);
    } else {
      trip_.reset();
      if (std::bernoulli_distribution(0.4)(random_)) {
        stay_ = std::uniform_int_distribution<int>(3, 12)(random_);
      }
    }
  }
  Send(input);
  WanderIn(std::chrono::milliseconds(500));
}

void Bot::Stroll() {
  const auto now = std::chrono::steady_clock::now();
  const std::map<uint32_t, protocol::Player>& players = parts_.players();
  if (duel_.state() != protocol::DUEL_NONE) {
    protocol::Input input;
    if (duel_.state() == protocol::DUEL_ASKED) {
      input.mutable_duel()->set_accept(true);
    }
    challenging_.clear();
    lost_since_.reset();
    if (duel_.state() == protocol::DUEL_FIGHTING) {
      input.set_target_player(duel_.opponent_id());
      Engage(input, std::chrono::seconds(1));
      return;
    }
    Send(input);
    WanderIn(std::chrono::seconds(1));
    return;
  }
  if (!guild_.war().enemy().empty() && land_ == 0) {
    GoToWar(parts_.world());
    return;
  }
  const auto named = [&players](const std::string& name) {
    return std::ranges::find_if(players, [&name](const auto& player) {
      return player.second.name() == name;
    });
  };
  if (!challenging_.empty() && now < challenge_until_) {
    if (const auto them = named(challenging_); them != players.end()) {
      const Place at{.x = them->second.drawn_x(), .z = them->second.drawn_z()};
      Trip up{.to_x = at.x, .to_z = at.z, .there = 3.0f};
      protocol::Input input = Travel(up, x_, z_).value_or(protocol::Input());
      if (std::hypot(at.x - x_, at.z - z_) < 4.0f &&
          now - asked_ > std::chrono::seconds(3)) {
        input.mutable_duel()->set_ask(challenging_);
        asked_ = now;
      }
      lost_since_.reset();
      Send(input);
      WanderIn(std::chrono::milliseconds(500));
      return;
    }
  } else {
    challenging_.clear();
  }
  if (!following_.empty() && now < follow_until_) {
    if (GoesAbout(now)) {
      GoAbout();
      return;
    }
    if (outing_) {
      outing_.reset();
      trip_.reset();
      tries_ = 0;
      SetOutFor(last_seen_);
      back_until_ =
          now + kWayBack +
          std::chrono::seconds(std::lround(
              std::hypot(last_seen_.x - x_, last_seen_.z - z_) / kHomeward));
    }
    if (const auto them = named(following_); them != players.end()) {
      back_until_.reset();
      journey_.reset();
      Beside(them->second);
      return;
    }
    // On the way back to where they were last.
    if (back_until_) {
      if (now < *back_until_ && (last_land_ == land_ || together_) &&
          Journey()) {
        WanderIn(std::chrono::milliseconds(500));
        return;
      }
      back_until_.reset();
      journey_.reset();
    }
    if (!lost_since_) {
      lost_since_ = now;
      if (const Gate* gate = GateTaken(
              static_cast<int>(land_), last_seen_.x, last_seen_.z,
              delves_ && std::ranges::contains(party_.members(), followed_,
                                               &protocol::PartyMember::id));
          gate != nullptr && followed_ != 0) {
        trip_ = GateTrip(*gate);
      }
    }
  } else {
    following_.clear();
  }
  std::optional<protocol::Input> input;
  if (!trip_ && stay_ <= 0) {
    trip_ = TownTrip(random_, Lands()[land_].middle);
  }
  if (trip_) {
    input = Travel(*trip_, x_, z_);
    if (!input) {
      if (trip_->through) {
        input.emplace().set_through(*trip_->through);
      }
      trip_.reset();
      stay_ = std::uniform_int_distribution<int>(3, 8)(random_);
    }
  }
  if (!input) {
    --stay_;
    input.emplace();
  }
  input->set_run(false);
  if (std::bernoulli_distribution(kJumpForFun)(random_)) {
    Jump();
  }
  Send(*input);
  WanderIn(trip_ ? std::chrono::seconds(1) : RandomHold(random_));
}

void Bot::GoToWar(const protocol::World& seen) {
  const auto now = std::chrono::steady_clock::now();
  const Sortie sortie =
      NextSortie({.guild = guild_.name(), .enemy = guild_.war().enemy()}, seen,
                 {.x = x_, .z = z_}, number_, std::chrono::system_clock::now());
  walking_up_ = false;
  lost_since_.reset();
  trip_.reset();
  enemy_ = sortie.enemy;
  protocol::Input input;
  const float away = std::hypot(sortie.to.x - x_, sortie.to.z - z_);
  if (enemy_ != 0) {
    input.set_target_player(enemy_);
    Engage(input, std::chrono::milliseconds(500));
    return;
  }
  if (away > kNearBehind) {
    if (now - walked_ < kWalkAgain * 2) {
      WanderIn(std::chrono::milliseconds(500));
      return;
    }
    *input.mutable_walk_to() = ToProtocol({.x = sortie.to.x, .z = sortie.to.z});
    walked_ = now;
  } else {
    Trip step{.to_x = sortie.to.x, .to_z = sortie.to.z, .there = 0.8f};
    input = Travel(step, x_, z_).value_or(protocol::Input());
  }
  Send(input);
  WanderIn(std::chrono::milliseconds(500));
}

const protocol::Player* Bot::me() const {
  const auto found = parts_.players().find(you_);
  return found != parts_.players().end() ? &found->second : nullptr;
}

void Bot::Attack(uint32_t monster) {
  protocol::Input input;
  input.set_target(monster);
  hunting_ = monster;
  walking_up_ = false;
  Engage(input, std::chrono::milliseconds(500));
}

void Bot::Beside(const protocol::Player& them) {
  const auto now = std::chrono::steady_clock::now();
  const protocol::Player* self = me();
  const Place at{.x = them.drawn_x(), .z = them.drawn_z()};
  followed_ = them.id();
  last_seen_ = at;
  last_land_ = land_;
  lost_since_.reset();
  Follower::Sight sight{.them = them,
                        .players = parts_.players(),
                        .you = you_,
                        .ground = ground_,
                        .fires = fires_};
  if (const uint32_t foe = assist_.Foe(them, parts_.monsters(), now);
      foe != 0) {
    if (RankOf(number_, share_, now) >= kFighters) {
      const auto prey = parts_.monsters().find(prey_);
      if (prey == parts_.monsters().end() ||
          prey->second.motion() == protocol::MOTION_DEAD ||
          std::hypot(prey->second.drawn_x() - at.x,
                     prey->second.drawn_z() - at.z) > 1.5f * kBesides) {
        prey_ = Prey(content_.monsters, parts_.monsters(), at, kBesides,
                     self != nullptr ? self->level() : 0, number_);
      }
    } else {
      prey_ = foe;
    }
    if (prey_ != 0) {
      Attack(prey_);
      return;
    }
    const protocol::Monster& fought = parts_.monsters().at(foe);
    sight.foe = Place{.x = fought.drawn_x(), .z = fought.drawn_z()};
  } else {
    prey_ = 0;
  }
  const uint32_t sit = EmoteNamed(content_, "sit");
  const uint32_t pet = EmoteNamed(content_, "pet");
  // The followers join in when the player strokes a pet.
  const bool strokes = pet != 0 && them.emote() == pet;
  if (strokes && !they_pet_) {
    gestures_.PetSoon(now);
  }
  they_pet_ = strokes;
  const std::vector<Seat>& seats = SeatsFor(content_.world, land_);
  if (const Seat* seat =
          seat_search_.Next(seats, content_.emotes, parts_.players(), them.id(),
                            you_, number_, now);
      seat != nullptr && !sight.foe) {
    TakeSeat(*seat);
    return;
  }
  const float yaw = self != nullptr ? self->yaw() : 0.0f;
  sight.still = self != nullptr && self->emote() != 0 &&
                (self->emote() == sit || self->emote() == pet);
  crowd_.Look(sight, {.x = x_, .z = z_}, yaw, now);
  const Place place = crowd_.place();
  const float behind = std::hypot(place.x - x_, place.z - z_);
  if (crowd_.stuck() && now >= by_path_until_) {
    by_path_until_ = now + kByPath;
  }
  const bool was_walking_up = walking_up_;
  walking_up_ = behind > (walking_up_ ? kNearBehind : kFarBehind) ||
                (now < by_path_until_ && !crowd_.settled());
  if (walking_up_) {
    if (!was_walking_up || now - walked_ >= kWalkAgain) {
      const Place to = CanStand(ground_, place, fires_) ? place : at;
      protocol::Input input;
      *input.mutable_walk_to() = ToProtocol({.x = to.x, .z = to.z});
      walked_ = now;
      Send(input);
    }
    WanderIn(kHeel);
    return;
  }
  if (was_walking_up) {
    crowd_.Arrive({.x = x_, .z = z_});
  }
  beside_ = true;
  protocol::Input gesture;
  if (self != nullptr && RidesOnWings(content_, *self)) {
    WanderIn(kHeel);
    return;
  }
  if (crowd_.settled() && !sight.foe) {
    gesture.set_emote(Gesture(!crowd_.sits(), now));
  }
  if (gesture.emote() == 0 && crowd_.sits() && !sight.foe && !sight.still &&
      now - sat_ > kSitAgain) {
    gesture.set_emote(sit);
    sat_ = now;
  }
  if (gesture.emote() != 0) {
    Send(gesture);
  }
  WanderIn(crowd_.settled() ? kAtEase : kHeel);
}

void Bot::TakeSeat(const Seat& seat) {
  const auto now = std::chrono::steady_clock::now();
  const protocol::Player* self = me();
  WanderIn(kAtEase);
  if (self == nullptr || now - walked_ < kWalkAgain ||
      SeatUnder(SeatsFor(content_.world, land_), content_.emotes, *self) != 0) {
    return;
  }
  walked_ = now;
  protocol::Input input;
  if (storey_ == seat.storey &&
      std::hypot(seat.at.x - x_, seat.at.z - z_) < kSeatReach) {
    input.set_sit(seat.id);
  } else {
    *input.mutable_walk_to() =
        ToProtocol({.x = seat.at.x, .z = seat.at.z, .storey = seat.storey});
  }
  Send(input);
}

bool Bot::GoesAbout(std::chrono::steady_clock::time_point now) const {
  const Land& land = Lands()[land_];
  return now >= roams_from_ && !Follows(number_, share_, now) &&
         guild_.war().enemy().empty() && !Calls(parts_.battle()) &&
         !land.battle && !land.dungeon;
}

bool Bot::WalkUp(Place place) {
  const auto now = std::chrono::steady_clock::now();
  const protocol::Player* self = me();
  if (now - walked_ < kWalkAgain ||
      (self != nullptr && (self->motion() == protocol::MOTION_RUN ||
                           self->motion() == protocol::MOTION_WALK))) {
    return true;
  }
  if (++tries_ > kMostTries) {
    return false;
  }
  protocol::Input input;
  *input.mutable_walk_to() = ToProtocol({.x = place.x, .z = place.z});
  walked_ = now;
  Send(input);
  return true;
}

void Bot::SetOutFor(Place place) {
  journey_ = place;
  left_ = std::numeric_limits<float>::infinity();
}

bool Bot::Journey() {
  if (!journey_) {
    return false;
  }
  const float left = std::hypot(journey_->x - x_, journey_->z - z_);
  if (left < kNearBehind) {
    return false;
  }
  if (left < left_ - kOnTheWay) {
    left_ = left;
    tries_ = 0;
  }
  return WalkUp(*journey_);
}

void Bot::GoAbout() {
  const auto now = std::chrono::steady_clock::now();
  const protocol::Player* self = me();
  if (terrain_ == nullptr || self == nullptr) {
    WanderIn(std::chrono::seconds(1));
    return;
  }
  const auto next_stop = [this] {
    ++stop_;
    arrived_.reset();
    trip_.reset();
    tries_ = 0;
  };
  if (!outing_) {
    outings_ = 0;
    lost_since_.reset();
    followed_ = 0;
    prey_ = 0;
    walking_up_ = false;
    crowd_.Leave();
    roams_ = together_ ? LandOfTurn(static_cast<int>(land_), number_,
                                    TurnOf(number_, now))
                       : land_;
  }
  if (!outing_ || stop_ >= outing_->stops.size()) {
    const Terrain& terrain =
        together_ ? ground_->Of(static_cast<int>(roams_)) : *terrain_;
    outing_ = PlanOuting(
        SightsFor(content_.world, roams_, terrain), terrain, number_,
        kMostOutings * TurnOf(number_, now) + outings_++ % kMostOutings);
    next_stop();
    stop_ = 0;
    journey_.reset();
    if (outing_->stops.empty()) {
      WanderIn(std::chrono::seconds(1));
      return;
    }
  }
  Outing& outing = *outing_;
  Outing::Stop& stop = outing.stops[stop_];
  const Place here{.x = x_, .z = z_};
  const float away = std::hypot(stop.at.x - x_, stop.at.z - z_);
  if (roams_ != land_ && !journey_) {
    SetOutFor(stop.at);
  }
  if (journey_) {
    if (away > kOnTheGrounds) {
      if (!Journey()) {
        // Without a way there, the turn goes on in this land.
        journey_.reset();
        roams_ = land_;
        stop_ = outing.stops.size();
      }
      WanderIn(std::chrono::milliseconds(500));
      return;
    }
    journey_.reset();
    tries_ = 0;
  }
  if (outing.kind == Outing::Kind::kHunt &&
      (stop_ > 0 || away < kOnTheGrounds)) {
    const auto prey = parts_.monsters().find(prey_);
    if (prey_ == 0 || prey == parts_.monsters().end() ||
        prey->second.motion() == protocol::MOTION_DEAD ||
        std::hypot(prey->second.drawn_x() - x_, prey->second.drawn_z() - z_) >
            2.0f * kPrey) {
      prey_ = Prey(content_.monsters, parts_.monsters(), here, kPrey,
                   self->level(), number_);
      prey_until_ = now + kGiveUpOnPrey;
    }
    if (prey_ != 0 && now < prey_until_) {
      Attack(prey_);
      return;
    }
    if (prey_ != 0) {
      prey_ = 0;
      next_stop();
      WanderIn(kRethink);
      return;
    }
  }
  if (!arrived_ && stop.walks) {
    if (!trip_) {
      trip_ = Trip{.to_x = stop.at.x, .to_z = stop.at.z, .there = kAtTheCorner};
    }
    std::optional<protocol::Input> input = Travel(*trip_, x_, z_);
    if (input) {
      input->set_run(false);
      Send(*input);
      WanderIn(std::chrono::milliseconds(500));
    } else {
      next_stop();
      WanderIn(kRethink);
    }
    return;
  }
  if (!arrived_ && away > kAtTheStop) {
    if (stop.face && away < 4.0f) {
      stop.at = Vacant(stop.at, you_, parts_.players(), ground_, fires_)
                    .value_or(here);
    }
    if (!WalkUp(stop.at)) {
      next_stop();
    }
    WanderIn(std::chrono::milliseconds(500));
    return;
  }
  if (!arrived_) {
    arrived_ = now;
  }
  if (std::chrono::duration<float>(now - *arrived_).count() >= stop.rest) {
    next_stop();
    WanderIn(kRethink);
    return;
  }
  protocol::Input gesture;
  if (stop.face) {
    looks_ = true;
    looking_.Face(std::atan2(stop.face->x - x_, stop.face->z - z_), self->yaw(),
                  now);
    gesture.set_emote(Gesture(true, now));
  }
  Send(gesture);
  WanderIn(kAtEase);
}

void Bot::Send(const protocol::Input& input) {
  keys_.set_x(input.x());
  keys_.set_z(input.z());
  keys_.set_run(input.run());
  keys_.set_attack(input.attack());
  keys_.set_target(input.target());
  keys_.set_target_player(input.target_player());
  protocol::Input with = input;
  with.set_jumps(keys_.jumps());
  with.set_jump(keys_.jump());
  with.set_rise(keys_.rise());
  with.set_dashes(keys_.dashes());
  with.set_dash_yaw(keys_.dash_yaw());
  if (input.has_walk_to()) {
    heading_ = PlaceOf(FromProtocol(input.walk_to()));
  }
  KeepDry(with);
  parts_.TellSeen(with);
  Write(Frame(with));
}

void Bot::Jump() {
  keys_.set_jumps(keys_.jumps() + 1);
  keys_.set_jump(true);
  hold_ = kHoldOnAMount;
}

void Bot::Dash(float yaw) {
  keys_.set_dashes(keys_.dashes() + 1);
  keys_.set_dash_yaw(yaw);
}

std::optional<Dashing::Run> Bot::Running() const {
  const protocol::Player* self = me();
  if (self == nullptr || dead_ || RidesOnWings(content_, *self) ||
      self->motion() != protocol::MOTION_RUN) {
    return std::nullopt;
  }
  const bool keyed = keys_.x() != 0.0f || keys_.z() != 0.0f;
  std::optional<Place> to;
  if (beside_) {
    to = crowd_.place();
  } else if (!keyed) {
    to = heading_;
  } else if (trip_) {
    to = Place{.x = trip_->to_x, .z = trip_->to_z};
  }
  Dashing::Run run{
      .yaw = keyed ? std::atan2(keys_.x(), keys_.z()) : self->yaw(),
      .fights = keys_.attack() || Lands()[land_].battle ||
                !guild_.war().enemy().empty()};
  if (keys_.attack()) {
    const std::optional<Bout> bout = BoutWith(keys_);
    run.left = bout ? bout->Away() : 0.0f;
  } else if (to) {
    run.left = std::hypot(to->x - x_, to->z - z_);
  }
  return run;
}

void Bot::KeepDry(protocol::Input& keys) const {
  if (ground_ != nullptr && height_ <= Coordinate()) {
    StayAshore(*ground_, {.x = x_, .z = z_, .storey = storey_}, keys);
  }
}

void Bot::Tick() {
  if (!connected_) {
    return;
  }
  if (beside_ || looks_) {
    const auto now = std::chrono::steady_clock::now();
    const protocol::Input walk =
        beside_ ? crowd_.Step({.x = x_, .z = z_}, now) : looking_.Step(now);
    keys_.set_x(walk.x());
    keys_.set_z(walk.z());
    keys_.set_run(walk.run());
    keys_.set_attack(false);
    keys_.set_target(0);
    keys_.set_target_player(0);
  }
  const bool rides = Accompany(std::chrono::steady_clock::now());
  if (ground_ != nullptr && !escort_.flies() && --look_ < 0) {
    const bool helps = JumpHelps(
        *ground_, {.x = x_, .z = z_, .storey = storey_, .height = height_},
        keys_);
    if (helps) {
      Jump();
    }
    look_ = helps ? kAfterAJump : kLooks;
  }
  if (ground_ != nullptr) {
    const std::optional<Dashing::Run> run = Running();
    const bool due =
        dashing_.Update(*ground_, {.x = x_, .z = z_, .storey = storey_}, run,
                        std::chrono::steady_clock::now(), random_);
    if (run && due) {
      Dash(run->yaw);
    }
  }
  // Movement and target alone. Actions must not repeat.
  protocol::Input keys = keys_;
  keys.set_ride(rides);
  KeepDry(keys);
  if (!dead_ && !fetches() &&
      gathering_.Reaches(you_, {.x = x_, .z = z_, .storey = storey_},
                         std::chrono::steady_clock::now())) {
    keys.mutable_item()->set_pick_up_all(true);
  }
  parts_.TellSeen(keys);
  Write(Frame(keys));
  tick_timer_.expires_after(std::chrono::milliseconds(50));
  tick_timer_.async_wait([this](std::error_code error) {
    if (!error) {
      Tick();
    }
  });
}

void Bot::Write(std::string frame) {
  outbox_.push_back(std::move(frame));
  // One write at a time.
  if (outbox_.size() > 1) {
    return;
  }
  const auto next = [this](const auto& self) -> void {
    asio::async_write(stream_, asio::buffer(outbox_.front()),
                      [this, self](std::error_code error, std::size_t) {
                        outbox_.pop_front();
                        if (error) {
                          connected_ = false;
                          outbox_.clear();
                          return;
                        }
                        if (!outbox_.empty()) {
                          self(self);
                        }
                      });
  };
  next(next);
}

void Bot::WanderIn(std::chrono::milliseconds wait) {
  timer_.expires_after(wait);
  timer_.async_wait([this](std::error_code error) {
    if (!error && connected_) {
      Wander();
    }
  });
}

void Bot::Leave() {
  Stop();
  std::error_code ignored;
  stream_.lowest_layer().close(ignored);
}

void Bot::Stop() {
  connected_ = false;
  timer_.cancel();
  hello_timer_.cancel();
  tick_timer_.cancel();
  std::error_code ignored;
  udp_socket_.close(ignored);
}

}  // namespace nanommo
