#include "tools/bot/bot.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <random>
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

#include "common/content/world.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/places.h"
#include "common/protocol/positions.h"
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
// Time on a path for a bot whose keys lead into something.
constexpr auto kByPath = std::chrono::seconds(3);
// This many of those who follow fight the same monster. The others take the
// ones within kBesides meters.
constexpr uint32_t kFighters = 12;
constexpr float kBesides = 10.0f;
constexpr auto kSitAgain = std::chrono::seconds(90);

// Of a bot that goes about. Meters.
constexpr float kPrey = 16.0f;
constexpr float kOnTheGrounds = 25.0f;
constexpr float kAtTheStop = 0.7f;
constexpr float kAtTheCorner = 0.9f;
constexpr float kInSight = 5.0f;
constexpr int kMostTries = 4;
constexpr auto kGiveUpOnPrey = std::chrono::seconds(25);
constexpr auto kWayBack = std::chrono::seconds(50);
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

// Built once per land and kept, for all bots of the process.
const Terrain& TerrainFor(const world::World& world, uint32_t land,
                          uint32_t seed) {
  static auto* const kTerrains = new std::map<uint32_t, Terrain>();
  return kTerrains
      ->try_emplace(land, seed, ShapeOf(world, static_cast<int>(land)))
      .first->second;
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
                       SightsOf(LandOf(world, static_cast<int>(land)), terrain))
                   .first->second;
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
  for (const protocol::Event& event : world.events()) {
    if (followed_ == 0 || event.player() != followed_) {
      continue;
    }
    if (event.kind() == protocol::EVENT_HIT && event.monster() != 0) {
      assist_.Hit(event.monster(), std::chrono::steady_clock::now());
    } else if (event.kind() == protocol::EVENT_HURT) {
      assist_.Hurt(std::chrono::steady_clock::now());
    }
  }
  if (!joins_.empty()) {
    for (const protocol::Chat& line : world.chat()) {
      if (std::string guild = AsksToWar(line); !guild.empty()) {
        asked_to_war_ = std::move(guild);
      }
    }
  }
  // Messages without a land, which would parse as land 0, the Meadows.
  if (!world.chat().empty() || !world.events().empty()) {
    return;
  }
  if (world.has_move()) {
    move_ = world.move();
    return;
  }
  if (world.has_inventory()) {
    bag_ = world.inventory();
    return;
  }
  if (world.has_quests()) {
    quests_ = world.quests();
    return;
  }
  if (world.has_guild()) {
    guild_ = world.guild();
    return;
  }
  if (world.has_invite()) {
    const std::string& guild = world.invite().guild();
    asked_in_ = (side_ && guild == side_->guild) ||
                (!joins_.empty() && guild == joins_);
    return;
  }
  if (world.has_duel()) {
    duel_ = world.duel();
    return;
  }
  if (world.has_party()) {
    party_ = world.party();
    return;
  }
  if (world.has_drops()) {
    gathering_.Take(world.drops(), std::chrono::steady_clock::now());
    return;
  }
  parts_.Add(world);
  you_ = world.you();
  // Pick a new target, or it would keep attacking the corpse.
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
  const uint32_t parts = std::max(world.parts(), 1u);
  newest_.resize(parts);
  if (world.part() < parts) {
    newest_[world.part()] = std::max(newest_[world.part()], world.sent());
  }
  if (const auto them = parts_.players().find(followed_);
      beside_ && them != parts_.players().end()) {
    crowd_.Track(them->second);
  }
  for (const protocol::Player& player : world.players()) {
    if (player.id() == world.you()) {
      const Position at = PositionIn(world, player);
      x_ = at.x.metres();
      z_ = at.z.metres();
      storey_ = at.storey;
      height_ = at.height;
      dead_ = player.motion() == protocol::MOTION_DEAD;
      if (!player.name().empty()) {
        name_ = player.name();
      }
      can_respawn_ = dead_ && world.respawn() == 0;
      health_ = static_cast<int>(player.health());
      // Sent once per second.
      if (player.max_health() != 0) {
        max_health_ = static_cast<int>(player.max_health());
      }
    }
  }
  skills_ = {world.skills().begin(), world.skills().end()};
  // Dodge a telegraphed skill, then pick a new target.
  std::optional<protocol::Input> out;
  const bool stands = !dead_ && !escort_.flies();
  if (stands) {
    out = StepOut(content_.monsters, parts_.monsters(), x_, z_);
  }
  if (stands && !out) {
    out = StepOut(parts_.blights(), x_, z_);
  }
  if (out) {
    if (!stepping_out_) {
      hunting_ = 0;
      trip_.reset();
      errand_.reset();
      Send(*out);
    }
    stepping_out_ = true;
    WanderIn(kRethink);
  } else {
    stepping_out_ = false;
  }
  if (world.land() != land_ && world.land() < Lands().size()) {
    land_ = world.land();
    trip_.reset();
    storyteller_.reset();
    asking_ = false;
    errand_.reset();
    crowd_.Leave();
    escort_.Reset();
    outing_.reset();
  }
  if ((terrain_ == nullptr || terrain_->seed() != world.seed()) &&
      world.seed() != 0 && world.land() < Lands().size()) {
    terrain_ = &TerrainFor(content_.world, world.land(), world.seed());
  }
  for (const protocol::Npc& npc : world.npcs()) {
    const auto kind = content_.npcs.kinds.find(npc.kind());
    if (kind != content_.npcs.kinds.end() && kind->second.talks()) {
      storyteller_ = npc;
    }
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
  } else if (side_) {
    action = Enlist(*side_, guild_, recruit_);
  }
  if (action) {
    protocol::Input keys = keys_;
    *keys.mutable_guild() = *action;
    Send(keys);
  }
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
  if (side_ && !charged_) {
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
  attack.set_attack(true);
  std::optional<Ground> ground;
  if (fighting) {
    const protocol::World seen = parts_.world();
    const uint32_t faction = FactionOf(seen);
    enemy_ =
        Defends(number_) ? NearestRival(faction, seen, x_, z_, kDefend) : 0;
    ground = NextGround(content_, faction, seen, number_);
    const uint32_t boss =
        ground ? Objective(content_, faction, seen, *ground, x_, z_) : 0;
    if (enemy_ == 0 && boss != 0) {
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
    Send(attack);
    WanderIn(std::chrono::seconds(1));
    return true;
  }
  if (fighting) {
    // walk_to finds the way through the canyons.
    if (now - walked_ >= kMarchAgain) {
      protocol::Input march;
      const Place to = ground ? ground->at : Place{};
      *march.mutable_walk_to() = ToProtocol({.x = to.x, .z = to.z});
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
                : NextErrand(content_, quests_, seen, x_, z_, random_());
}

void Bot::Plan() {
  // A march comes before quests and rests.
  if (marches() && (!errand_ || errand_->kind != Errand::Kind::kMarch) &&
      March(content_, parts_.world(), static_cast<int>(land_))) {
    trip_.reset();
    errand_.reset();
    stay_ = 0;
  }
  if (trip_ || stay_ != 0) {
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
  asking_ = storyteller_ && std::bernoulli_distribution(kAskForAStory)(random_);
  trip_ = asking_   ? Trip{.to_x = storyteller_->drawn_x(),
                           .to_z = storyteller_->drawn_z()}
          : stroll_ ? NearTrip(random_, kHuntReach)
                    : RandomTrip(random_,
                                 RandomGate(random_, static_cast<int>(land_)));
}

void Bot::GoOn() {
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
    case Errand::Kind::kGather:
      // Tick() asks for it.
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

void Bot::UseASkill(protocol::Input& input) {
  if (!skills_.empty() && std::bernoulli_distribution(kUseASkill)(random_)) {
    input.set_skill(skills_[std::uniform_int_distribution<std::size_t>(
        0, skills_.size() - 1)(random_)]);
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
      // Picked up again once the mount is in its slot.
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
    const uint32_t jumps = keys_.jumps();
    keys_ = protocol::Input();
    keys_.set_jumps(jumps);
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
    } else if (duel_.state() == protocol::DUEL_FIGHTING) {
      input.set_attack(true);
      input.set_target_player(duel_.opponent_id());
      UseASkill(input);
    }
    challenging_.clear();
    lost_since_.reset();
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
      back_until_ = now + kWayBack;
    }
    if (const auto them = named(following_); them != players.end()) {
      back_until_.reset();
      Beside(them->second);
      return;
    }
    // On the way back to where they were last.
    if (back_until_) {
      if (now < *back_until_ && last_land_ == land_ &&
          std::hypot(last_seen_.x - x_, last_seen_.z - z_) > kInSight &&
          WalkUp(last_seen_)) {
        WanderIn(std::chrono::milliseconds(500));
        return;
      }
      back_until_.reset();
    }
    if (!lost_since_) {
      lost_since_ = now;
      if (const Gate* gate =
              GateTaken(static_cast<int>(land_), last_seen_.x, last_seen_.z,
                        std::ranges::contains(party_.members(), followed_,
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
    trip_ = TownTrip(random_);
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
    input.set_attack(true);
    input.set_target_player(enemy_);
    UseASkill(input);
  } else if (away > kNearBehind) {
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
  input.set_attack(true);
  input.set_target(monster);
  hunting_ = monster;
  walking_up_ = false;
  UseASkill(input);
  Send(input);
  WanderIn(std::chrono::milliseconds(500));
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
                        .terrain = terrain_};
  if (const uint32_t foe = assist_.Foe(them, parts_.monsters(), now);
      foe != 0) {
    if (RankOf(number_, share_, now) >= kFighters) {
      const auto prey = parts_.monsters().find(prey_);
      if (prey == parts_.monsters().end() ||
          prey->second.motion() == protocol::MOTION_DEAD ||
          std::hypot(prey->second.drawn_x() - at.x,
                     prey->second.drawn_z() - at.z) > 1.5f * kBesides) {
        prey_ = Prey(parts_.monsters(), at, kBesides,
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
      const Place to = CanStand(terrain_, place) ? place : at;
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
  }
  if (!outing_ || stop_ >= outing_->stops.size()) {
    outing_ = PlanOuting(
        SightsFor(content_.world, land_, *terrain_), *terrain_, number_,
        kMostOutings * TurnOf(number_, now) + outings_++ % kMostOutings);
    next_stop();
    stop_ = 0;
    if (outing_->stops.empty()) {
      WanderIn(std::chrono::seconds(1));
      return;
    }
  }
  Outing::Stop& stop = outing_->stops[stop_];
  const Place here{.x = x_, .z = z_};
  const float away = std::hypot(stop.at.x - x_, stop.at.z - z_);
  if (outing_->kind == Outing::Kind::kHunt &&
      (stop_ > 0 || away < kOnTheGrounds)) {
    const auto prey = parts_.monsters().find(prey_);
    if (prey_ == 0 || prey == parts_.monsters().end() ||
        prey->second.motion() == protocol::MOTION_DEAD ||
        std::hypot(prey->second.drawn_x() - x_, prey->second.drawn_z() - z_) >
            2.0f * kPrey) {
      prey_ = Prey(parts_.monsters(), here, kPrey, self->level(), number_);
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
      stop.at =
          Vacant(stop.at, you_, parts_.players(), terrain_).value_or(here);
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
  KeepDry(with);
  parts_.TellSeen(with);
  Write(Frame(with));
}

void Bot::Jump() {
  keys_.set_jumps(keys_.jumps() + 1);
  keys_.set_jump(true);
  hold_ = kHoldOnAMount;
}

void Bot::KeepDry(protocol::Input& keys) const {
  if (terrain_ != nullptr && height_ <= Coordinate()) {
    StayAshore(*terrain_, {.x = x_, .z = z_, .storey = storey_}, keys);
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
  if (terrain_ != nullptr && !escort_.flies() && --look_ < 0) {
    const bool helps = JumpHelps(
        *terrain_, {.x = x_, .z = z_, .storey = storey_, .height = height_},
        keys_);
    if (helps) {
      Jump();
    }
    look_ = helps ? kAfterAJump : kLooks;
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
