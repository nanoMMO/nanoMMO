#include "tools/bot/bot.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <iterator>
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

#include "common/protocol/nanommo.pb.h"
#include "common/protocol/positions.h"
#include "common/terrain/lands.h"
#include "tools/bot/bag.h"
#include "tools/bot/campus.h"
#include "tools/bot/factions.h"

namespace nanommo {

namespace {

// What a bot says now and then, when it gets where it was going.
constexpr std::array<const char*, 6> kLines = {
    "hi all",
    "anyone up for the Ashlands?",
    "careful, skeletons over here",
    "nice view from up here",
    "where is everyone going?",
    "brb",
};

// What a bot asks the storyteller for a story about: three words from the
// game, which the model knows.
constexpr std::array<const char*, 12> kWords = {
    "sword",  "gate",   "skeleton", "meadow", "ash",    "knight",
    "dragon", "castle", "forest",   "river",  "island", "gold",
};

constexpr double kAskForAStory = 0.125;

// In a fight, a bot uses a skill it knows at what it fights with one look in
// four, as players do. Out of one it keeps them, since the server drops a
// skill at one foe with none picked.
constexpr double kUseASkill = 0.25;

// How often a bot that follows a player looks again, near them, and how
// often it asks the world again for the way to them from further off, as they
// move. Past kFarBehind metres from its place it takes the way, which goes
// round trees, rocks and walls, until it's back within kNearBehind.
constexpr std::chrono::milliseconds kHeel{200};
constexpr auto kWalkAgain = std::chrono::seconds(1);
constexpr float kFarBehind = 8.0f;
constexpr float kNearBehind = 6.0f;

// A potion's cooldown, so that a bot doesn't ask for one the server refuses.
constexpr std::chrono::seconds kDrinkEvery{10};

// How close a bot gets for an errand, in metres. Near enough to swing for a
// monster, as the server runs it the rest of the way, which still hits a moving
// boss, and within the four metres an NPC hears you from.
constexpr float kSwing = 6.0f;
constexpr float kTalk = 3.0f;
// The longest a bot at war waits at its camp for the rest of its side.
constexpr auto kMuster = std::chrono::seconds(90);

// How far from its town's middle a strolling bot goes when it hunts, in
// metres, past the wall, where the monsters are.
constexpr float kHuntReach = 60.0f;

// How soon a bot thinks again once the monster it hunts is dead: soon, but
// not before what it sent last has gone out.
constexpr std::chrono::milliseconds kRethink{100};

std::string RandomWords(std::mt19937& random) {
  std::vector<const char*> words;
  std::ranges::sample(kWords, std::back_inserter(words), 3, random);
  return absl::StrJoin(words, " ");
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
      campus_(campus),
      number_(seed),
      faction_(FactionFor(content, seed)) {}

void Bot::Start(const asio::ip::tcp::resolver::results_type& server,
                const std::string& token) {
  // The resolver keeps the name we looked up, which the certificate must have.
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
  // Blocking is fine: a hello this small fits in the socket's buffer.
  protocol::Hello hello;
  hello.set_token(token);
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

// Reading every world keeps the server's writes to us from backing up.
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
  // A bot hears the blows the player it follows strikes and takes, to fight
  // with them.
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
  // Chat and events have no land in them, which would read as the Meadows,
  // and neither does a move. The bot goes by the world for the rest.
  if (!world.chat().empty() || !world.events().empty()) {
    return;
  }
  if (world.has_move()) {
    move_ = world.move();
    return;
  }
  // Our bag comes on its own too, with nothing of the world in it.
  if (world.has_inventory()) {
    bag_ = world.inventory();
    return;
  }
  if (world.has_quests()) {
    quests_ = world.quests();
    return;
  }
  // A bot doesn't say yes to a duel or a party, nor to a guild that asks it
  // in, unless it's at war and that's its side's guild, or it's the guild it
  // joins. It keeps its guild's news, for the war.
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
  if (world.has_duel() || world.has_party()) {
    return;
  }
  parts_.Add(world);
  // Once the monster it hunts is dead, the bot thinks again, and doesn't swing
  // at the body for as long as it holds its input.
  if (hunting_ != 0 && Dead(world, hunting_)) {
    hunting_ = 0;
    WanderIn(kRethink);
  }
  // And so does one at war once the enemy it's after is dead.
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
  for (const protocol::Player& player : world.players()) {
    if (player.id() == world.you()) {
      // From the part's origin, as it came.
      const Position at = PositionIn(world, player);
      x_ = at.x.metres();
      z_ = at.z.metres();
      dead_ = player.motion() == protocol::MOTION_DEAD;
      if (!player.name().empty()) {
        name_ = player.name();
      }
      can_respawn_ = dead_ && world.respawn() == 0;
      health_ = static_cast<int>(player.health());
      // The most comes once a second, with the names.
      if (player.max_health() != 0) {
        max_health_ = static_cast<int>(player.max_health());
      }
    }
  }
  skills_ = {world.skills().begin(), world.skills().end()};
  // In a monster's coming skill the bot runs out of it, as players learn to,
  // and sets the rest aside until it's clear. Then it thinks again from where
  // it is, as its trip counted on getting closer and boss skills come in a row.
  if (const std::optional<protocol::Input> out =
          dead_ ? std::nullopt
                : StepOut(content_.monsters, parts_.monsters(), x_, z_)) {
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
  // Through a gate: the trip was for the land we left.
  if (world.land() != land_ && world.land() < Lands().size()) {
    land_ = world.land();
    trip_.reset();
    storyteller_.reset();
    asking_ = false;
    errand_.reset();
  }
  for (const protocol::Npc& npc : world.npcs()) {
    const auto kind = content_.npcs.kinds.find(npc.kind());
    if (kind != content_.npcs.kinds.end() && kind->second.talks()) {
      storyteller_ = npc;
    }
  }
}

void Bot::Wander() {
  hunting_ = 0;
  enemy_ = 0;
  // A bot does one thing at a time about its guild, with its keys as they
  // are: says yes to the guild it was waiting for, once it's asked, or at war
  // as its side's leader, founds it, takes it to war and asks the rest in.
  std::optional<protocol::GuildAction> action;
  if (asked_in_) {
    asked_in_ = false;
    action.emplace().set_accept(true);
  } else if (side_) {
    action = Enlist(*side_, guild_, recruit_);
  }
  if (action) {
    protocol::Input keys = keys_;
    *keys.mutable_guild() = *action;
    Send(keys);
  }
  // A dead bot comes back as soon as it can, as most players do.
  if (dead_) {
    if (can_respawn_) {
      protocol::Input respawn;
      respawn.set_respawn(true);
      Send(respawn);
    }
    WanderIn(std::chrono::seconds(1));
    return;
  }
  if (still_) {
    WanderIn(std::chrono::seconds(1));
    return;
  }
  const bool hunting = std::chrono::steady_clock::now() < hunt_until_;
  if (stroll_ && !hunting) {
    Stroll();
    return;
  }
  // At war a bot waits at its side's camp until the whole side is in the guild,
  // letting the sides charge in lines, not where each bot spawns. After a
  // minute and a half it goes anyway, for a side whose bots don't all log in.
  if (side_ && !charged_) {
    const auto now = std::chrono::steady_clock::now();
    const bool in = guild_.name() == side_->guild;
    if (in && !joined_) {
      joined_ = now;
    }
    charged_ = (in && guild_.members_size() >= side_->size) ||
               (joined_ && now - *joined_ >= kMuster);
    if (!charged_) {
      Trip camp{.to_x = side_->camp_x, .to_z = side_->camp_z, .there = 1.0f};
      Send(Travel(camp, x_, z_).value_or(protocol::Input()));
      WanderIn(std::chrono::seconds(1));
      return;
    }
  }
  // In its guild, it goes for the nearest enemy it can see, before anything
  // else, and the server runs it up to them.
  if (side_ && guild_.name() == side_->guild) {
    enemy_ = NearestEnemy(*side_, parts_.world(), x_, z_);
  }
  // In Campus Martius a defender first fights a rival who comes near. Otherwise
  // it goes for a standard's boss not its faction's, or with two held a rival
  // tower, which the server runs it up to, or the nearest rival in sight.
  const bool fighting = campus_ && Lands()[land_].battle;
  if (fighting) {
    const protocol::World seen = parts_.world();
    const uint32_t faction = FactionOf(seen);
    enemy_ =
        Defends(number_) ? NearestRival(faction, seen, x_, z_, kDefend) : 0;
    if (const uint32_t boss =
            Objective(content_, faction, seen, number_, x_, z_);
        enemy_ == 0 && boss != 0) {
      trip_.reset();
      errand_.reset();
      protocol::Input attack;
      attack.set_attack(true);
      attack.set_target(boss);
      Send(attack);
      WanderIn(std::chrono::seconds(1));
      return;
    }
    if (enemy_ == 0) {
      enemy_ = NearestRival(faction, seen, x_, z_);
    }
  }
  if (enemy_ != 0) {
    trip_.reset();
    errand_.reset();
    protocol::Input attack;
    attack.set_attack(true);
    attack.set_target_player(enemy_);
    Send(attack);
    WanderIn(std::chrono::seconds(1));
    return;
  }
  // And with none in sight, it makes for the middle of the field, where the
  // charges from the three bases meet.
  if (fighting) {
    Trip middle{.to_x = 0.0f, .to_z = 0.0f};
    Send(Travel(middle, x_, z_).value_or(RandomDirection(random_)));
    WanderIn(std::chrono::seconds(1));
    return;
  }
  // Quests come first: a bot hunts what they ask for, and takes and turns them
  // in, as players do, whenever its world has some of that around it.
  if (!trip_ && stay_ == 0) {
    const protocol::World seen = parts_.world();
    // Before them, it swears to its faction, at its herald, where it sees them
    // or where they stand in its land, as a new player might on their first
    // day.
    errand_ = !swore_ && !Sworn(seen)
                  ? Oath(content_, faction_, seen, static_cast<int>(land_))
                  : std::nullopt;
    // Sworn, it goes to Campus Martius with its herald while it's open.
    if (!errand_ && campus_) {
      errand_ = March(content_, seen, static_cast<int>(land_));
    }
    if (!errand_) {
      errand_ = NextErrand(content_, quests_, seen, x_, z_, random_());
    }
    if (errand_) {
      trip_ =
          Trip{.to_x = errand_->x,
               .to_z = errand_->z,
               .there = errand_->kind == Errand::Kind::kHunt ? kSwing : kTalk};
    }
  }
  // Otherwise, like players, a bot goes somewhere on the island, and stays
  // around there for a while. One trip in eight goes to the storyteller, once
  // the bot has seen it, for a story.
  if (!trip_ && stay_ == 0) {
    asking_ =
        storyteller_ && std::bernoulli_distribution(kAskForAStory)(random_);
    // A strolling bot out hunting keeps near its town, and to its land.
    trip_ =
        asking_ ? Trip{.to_x = storyteller_->drawn_x(),
                       .to_z = storyteller_->drawn_z()}
        : stroll_
            ? NearTrip(random_, kHuntReach)
            : RandomTrip(random_, RandomGate(random_, static_cast<int>(land_)));
  }
  std::optional<protocol::Input> input;
  std::string say;
  std::optional<protocol::Talk> talk;
  if (trip_) {
    input = Travel(*trip_, x_, z_);
    if (!input && errand_) {
      // There, unless it stopped getting closer, at the sea or a lake, when it
      // wanders around for a while instead. The next errand goes after
      // whatever's nearest then, as monsters move.
      if (std::hypot(trip_->to_x - x_, trip_->to_z - z_) < trip_->there) {
        input.emplace();
        if (errand_->kind == Errand::Kind::kHunt) {
          input->set_attack(true);
          // Picked first, as a player clicks it, so the swings go for it.
          input->set_target(errand_->monster);
          hunting_ = errand_->monster;
          UseASkill(*input);
        } else if (errand_->kind == Errand::Kind::kTake) {
          *input->mutable_take() = errand_->quest;
        } else if (errand_->kind == Errand::Kind::kSwear) {
          // A bot that set off before it saw the herald sees them here, or
          // gives up, as nobody stands there.
          const std::optional<Errand> oath =
              errand_->herald != 0 ? errand_
                                   : Oath(content_, faction_, parts_.world(),
                                          static_cast<int>(land_));
          if (oath && oath->herald != 0) {
            input->set_enlist(oath->herald);
          }
          swore_ = true;
        } else if (errand_->kind == Errand::Kind::kMarch) {
          // As for an oath, whoever it sees there.
          const std::optional<Errand> march =
              errand_->herald != 0
                  ? errand_
                  : March(content_, parts_.world(), static_cast<int>(land_));
          if (march && march->herald != 0) {
            input->set_march(march->herald);
          }
        } else {
          *input->mutable_turn_in() = errand_->quest;
        }
      } else {
        stay_ = std::uniform_int_distribution<int>(5, 15)(random_);
      }
      trip_.reset();
      errand_.reset();
    } else if (!input) {
      trip_.reset();
      stay_ = std::uniform_int_distribution<int>(5, 15)(random_);
      if (asking_ && storyteller_) {
        asking_ = false;
        talk.emplace();
        talk->set_npc(storyteller_->id());
        talk->set_words(RandomWords(random_));
      } else if (std::bernoulli_distribution(0.25)(random_)) {
        say = kLines[std::uniform_int_distribution<std::size_t>(
            0, kLines.size() - 1)(random_)];
      }
    }
  }
  if (!input) {
    --stay_;
    input = RandomDirection(random_);
  }
  // As a player would, a bot drinks a potion when it's hurt, and wears what
  // it finds, which keeps the servers saving and sending bags.
  const auto now = std::chrono::steady_clock::now();
  if (const std::optional<protocol::ItemAction> item =
          Tend(content_.items, bag_, health_, max_health_,
               now - drank_ >= kDrinkEvery)) {
    *input->mutable_item() = *item;
    if (item->has_use()) {
      drank_ = now;
    }
  }
  input->set_say(say);
  if (talk) {
    *input->mutable_talk() = *talk;
  }
  Send(*input);
  WanderIn(trip_ ? std::chrono::seconds(1) : RandomHold(random_));
}

void Bot::UseASkill(protocol::Input& input) {
  if (!skills_.empty() && std::bernoulli_distribution(kUseASkill)(random_)) {
    input.set_skill(skills_[std::uniform_int_distribution<std::size_t>(
        0, skills_.size() - 1)(random_)]);
  }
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
  keeping_up_ = {};
  walking_up_ = false;
  assist_ = {};
  lost_since_.reset();
  trip_.reset();
  stay_ = 0;
}

std::chrono::steady_clock::duration Bot::lost() const {
  const auto now = std::chrono::steady_clock::now();
  if (!lost_since_ || dead_ || following_.empty() || now >= follow_until_ ||
      now < hunt_until_) {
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

void Bot::Stroll() {
  const auto now = std::chrono::steady_clock::now();
  const protocol::World seen = parts_.world();
  // A duel comes first: it says yes to whoever asks, waits through the
  // countdown, and fights until it's over, as a player would.
  const protocol::Duel& duel = seen.duel();
  if (duel.state() != protocol::DUEL_NONE) {
    protocol::Input input;
    if (duel.state() == protocol::DUEL_ASKED) {
      input.mutable_duel()->set_accept(true);
    } else if (duel.state() == protocol::DUEL_FIGHTING) {
      input.set_attack(true);
      input.set_target_player(duel.opponent_id());
      UseASkill(input);
    }
    challenging_.clear();
    lost_since_.reset();
    Send(input);
    WanderIn(std::chrono::seconds(1));
    return;
  }
  // Going up to the one it challenges, and asking them, every few seconds.
  if (!challenging_.empty() && now < challenge_until_) {
    const auto them = std::ranges::find_if(
        seen.players(),
        [this](const protocol::Player& p) { return p.name() == challenging_; });
    if (them != seen.players().end()) {
      Trip up{.to_x = them->drawn_x(), .to_z = them->drawn_z(), .there = 3.0f};
      protocol::Input input = Travel(up, x_, z_).value_or(protocol::Input());
      if (std::hypot(them->drawn_x() - x_, them->drawn_z() - z_) < 4.0f &&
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
  // After the player it follows, while it can see them, it fights what they
  // fight, which the server runs it up to, round what's in the way.
  if (!following_.empty() && now < follow_until_) {
    const auto them = std::ranges::find_if(
        seen.players(),
        [this](const protocol::Player& p) { return p.name() == following_; });
    if (them != seen.players().end()) {
      followed_ = them->id();
      lost_since_.reset();
      if (const uint32_t foe = assist_.Foe(*them, parts_.monsters(), now);
          foe != 0) {
        protocol::Input input;
        input.set_attack(true);
        input.set_target(foe);
        hunting_ = foe;
        walking_up_ = false;
        UseASkill(input);
        Send(input);
        WanderIn(std::chrono::milliseconds(500));
        return;
      }
      // Otherwise it keeps to a place of its own round them, taking the
      // world's way up to them from further off, and near them the keys,
      // slowing as it gets there.
      const Place place =
          FollowPlace(number_, them->drawn_x(), them->drawn_z());
      const float behind = std::hypot(place.x - x_, place.z - z_);
      const bool was_walking_up = walking_up_;
      walking_up_ = walking_up_ ? behind > kNearBehind : behind > kFarBehind;
      if (walking_up_) {
        if (!was_walking_up || now - walked_ >= kWalkAgain) {
          protocol::Input input;
          *input.mutable_walk_to() =
              ToProtocol({.x = them->drawn_x(), .z = them->drawn_z()});
          walked_ = now;
          Send(input);
        }
      } else {
        Send(KeepUp(keeping_up_, place, x_, z_,
                    them->motion() == protocol::MOTION_RUN));
      }
      WanderIn(kHeel);
      return;
    }
    if (!lost_since_) {
      lost_since_ = now;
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
      // There, or as near as the houses let it get, where it stands a while.
      trip_.reset();
      stay_ = std::uniform_int_distribution<int>(3, 8)(random_);
    }
  }
  if (!input) {
    --stay_;
    input.emplace();
  }
  input->set_run(false);
  Send(*input);
  WanderIn(trip_ ? std::chrono::seconds(1) : RandomHold(random_));
}

void Bot::Send(const protocol::Input& input) {
  keys_.set_x(input.x());
  keys_.set_z(input.z());
  keys_.set_run(input.run());
  keys_.set_attack(input.attack());
  keys_.set_target(input.target());
  keys_.set_target_player(input.target_player());
  // With the newest world it has whole, as the client does.
  protocol::Input with = input;
  with.set_seen(parts_.whole());
  Write(Frame(with));
}

void Bot::Tick() {
  if (!connected_) {
    return;
  }
  // The keys alone, so that nothing else it did happens again.
  protocol::Input keys = keys_;
  keys.set_seen(parts_.whole());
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
  // One write at a time on a stream: the next starts as this one ends.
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
