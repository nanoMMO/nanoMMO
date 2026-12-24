// Test client that breaks one rule of the protocol at a time, see
// docs/networking.md.
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "asio/ssl/context.hpp"

#include "client/net/connection.h"
#include "common/protocol/login_client.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/positions.h"
#include "common/protocol/settings.h"
#include "common/protocol/tls.h"
#include "common/protocol/version.h"
#include "server/world/history.h"
#include "tools/cheat/measure.h"

namespace {

constexpr uint16_t kLoginPort = 7778;
constexpr uint16_t kWorldPort = 7777;
// Second instance of the world, as during a deploy.
constexpr uint16_t kNextPort = 7877;
// Twice the lease's TTL of 10 s.
constexpr auto kKnocking = std::chrono::seconds(20);
constexpr char kWorld[] = "Ember";
// Same as the server's tick.
constexpr auto kTick = std::chrono::milliseconds(50);
constexpr auto kEachWay = std::chrono::seconds(3);
// Claimed age of the drawn snapshot. kDrawn matches the client, kStale is too
// old.
constexpr auto kDrawn = std::chrono::milliseconds(100);
constexpr auto kStale = std::chrono::milliseconds(1000);
constexpr char kFarmers[] = "Farmers";
constexpr char kFeeders[] = "Feeders";

absl::StatusOr<nanommo::protocol::LoginReply> Ask(
    asio::ssl::context& tls, const nanommo::protocol::LoginRequest& request) {
  absl::StatusOr<nanommo::protocol::LoginReply> reply =
      nanommo::LogIn("localhost", kLoginPort, tls, request);
  if (reply.ok() && !reply->ok()) {
    return absl::PermissionDeniedError(reply->error());
  }
  return reply;
}

// Returns a token for the world.
absl::StatusOr<std::string> Enter(asio::ssl::context& tls,
                                  const std::string& name,
                                  const std::string& password) {
  nanommo::protocol::LoginRequest request;
  request.set_username(name);
  request.set_password(password);
  request.set_version(nanommo::kVersion);
  absl::StatusOr<nanommo::protocol::LoginReply> reply = Ask(tls, request);
  if (absl::IsPermissionDenied(reply.status())) {
    request.set_new_account(true);
    reply = Ask(tls, request);
  }
  if (!reply.ok()) {
    return reply.status();
  }
  const auto mine = [](const nanommo::protocol::LoginReply& listed) {
    for (const nanommo::protocol::CharacterListing& character :
         listed.characters()) {
      if (character.world() == kWorld) {
        return character.id();
      }
    }
    return uint32_t{0};
  };
  nanommo::protocol::LoginRequest next;
  next.set_session(reply->session());
  uint32_t character = mine(*reply);
  if (character == 0) {
    nanommo::protocol::LoginRequest create = next;
    create.set_create_character(true);
    create.set_world(kWorld);
    create.set_name(name);
    reply = Ask(tls, create);
    if (!reply.ok()) {
      return reply.status();
    }
    character = mine(*reply);
  }
  next.set_enter(true);
  next.set_character(character);
  reply = Ask(tls, next);
  if (!reply.ok()) {
    return reply.status();
  }
  return reply->token();
}

const nanommo::protocol::Player* Player(const nanommo::protocol::World& world,
                                        uint32_t id) {
  for (const nanommo::protocol::Player& player : world.players()) {
    if (player.id() == id) {
      return &player;
    }
  }
  return nullptr;
}

const nanommo::protocol::Player* Us(const nanommo::protocol::World& world) {
  return Player(world, world.you());
}

const nanommo::protocol::Player* Named(const nanommo::protocol::World& world,
                                       const std::string& name) {
  for (const nanommo::protocol::Player& player : world.players()) {
    if (player.name() == name) {
      return &player;
    }
  }
  return nullptr;
}

const nanommo::protocol::Monster* Monster(const nanommo::protocol::World& world,
                                          uint32_t id) {
  for (const nanommo::protocol::Monster& monster : world.monsters()) {
    if (monster.id() == id) {
      return &monster;
    }
  }
  return nullptr;
}

// Living monster whose distance is closest to `away` meters, or 0.
uint32_t Pick(const nanommo::protocol::World& world,
              const nanommo::protocol::Player& us, float away) {
  uint32_t picked = 0;
  float best = std::numeric_limits<float>::max();
  for (const nanommo::protocol::Monster& monster : world.monsters()) {
    const float off = std::abs(std::hypot(monster.drawn_x() - us.drawn_x(),
                                          monster.drawn_z() - us.drawn_z()) -
                               away);
    if (monster.health() > 0 && off < best) {
      best = off;
      picked = monster.id();
    }
  }
  return picked;
}

enum class Cheat {
  kWalk,
  kSpeed,
  kTeleport,
  kReach,
  kFight,
  kRapid,
  kSwing,
  kCancel,
  kTake,
  kSwap,
  kRun,
  kTwice,
  kDuel,
  kStale,
  kFeed,
  kFarm
};

nanommo::protocol::Input Move(const nanommo::protocol::Place& from,
                              const nanommo::protocol::Place& to) {
  nanommo::protocol::Input input;
  nanommo::protocol::ItemMove* move = input.mutable_item()->mutable_move();
  *move->mutable_from() = from;
  *move->mutable_to() = to;
  return input;
}

uint32_t FreeSlot(const nanommo::protocol::Inventory& inventory) {
  uint32_t slot = 0;
  while (inventory.bag().contains(slot)) {
    ++slot;
  }
  return slot;
}

nanommo::protocol::Input Trading(const nanommo::protocol::TradeAction& action) {
  nanommo::protocol::Input input;
  *input.mutable_trade() = action;
  return input;
}

std::string Count(const nanommo::protocol::Inventory& inventory,
                  uint32_t item) {
  int count = 0;
  for (const auto& [slot, stack] : inventory.bag()) {
    count += stack.item() == item ? 1 : 0;
  }
  for (const auto& [slot, stack] : inventory.worn()) {
    count += stack.item() == item ? 1 : 0;
  }
  return absl::StrCat(count, count == 1 ? " sword" : " swords");
}

std::optional<uint32_t> SlotOf(const nanommo::protocol::Inventory& inventory,
                               uint32_t item) {
  for (const auto& [slot, stack] : inventory.bag()) {
    if (stack.item() == item) {
      return slot;
    }
  }
  return std::nullopt;
}

int Back(asio::ssl::context& tls, const std::string& name,
         const std::string& password, uint32_t sword) {
  std::this_thread::sleep_for(std::chrono::seconds(1));
  absl::StatusOr<std::string> token = Enter(tls, name, password);
  if (!token.ok()) {
    std::cerr << "cheat: " << name << " couldn't come back: " << token.status()
              << "\n";
    return 1;
  }
  absl::StatusOr<std::unique_ptr<nanommo::Connection>> back =
      nanommo::Connection::Create("localhost", kWorldPort, tls, *token, false);
  if (!back.ok()) {
    std::cerr << "cheat: " << back.status() << "\n";
    return 1;
  }
  while ((*back)->connected() && (*back)->inventory().bag().empty()) {
    (*back)->Poll();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  std::cout << "cheat: " << name << " is back, and has "
            << Count((*back)->inventory(), sword) << std::endl;
  return 0;
}

// nullptr if the second instance refuses the player.
std::unique_ptr<nanommo::Connection> Second(asio::ssl::context& tls,
                                            const std::string& name,
                                            const std::string& password) {
  absl::StatusOr<std::string> token = Enter(tls, name, password);
  if (!token.ok()) {
    return nullptr;
  }
  absl::StatusOr<std::unique_ptr<nanommo::Connection>> second =
      nanommo::Connection::Create("localhost", kNextPort, tls, *token, false);
  if (!second.ok()) {
    return nullptr;
  }
  const auto start = std::chrono::steady_clock::now();
  while ((*second)->connected() && (*second)->inventory().worn().empty() &&
         std::chrono::steady_clock::now() - start < std::chrono::seconds(3)) {
    (*second)->Poll();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  if (!(*second)->connected() || (*second)->inventory().worn().empty()) {
    return nullptr;
  }
  return *std::move(second);
}

int Trade(asio::ssl::context& tls, const std::string& name,
          const std::string& password, Cheat cheat, const std::string& partner,
          std::unique_ptr<nanommo::Connection> connection) {
  nanommo::protocol::Place hand;
  hand.set_worn(nanommo::items::SLOT_MAIN_HAND);
  // 0 until the bag arrives.
  uint32_t sword = 0;
  std::chrono::steady_clock::time_point asked;
  bool open = false;
  bool stowed = false;
  std::optional<uint32_t> offered;
  std::optional<std::chrono::steady_clock::time_point> moved;
  bool ready = false;
  // Retried, since the lease becomes free when it expires.
  std::unique_ptr<nanommo::Connection> next;
  bool knocking = cheat == Cheat::kTwice;
  const auto started = std::chrono::steady_clock::now();
  std::chrono::steady_clock::time_point knocked;
  while (connection->connected()) {
    connection->Poll();
    if (knocking &&
        std::chrono::steady_clock::now() - knocked >= std::chrono::seconds(1)) {
      knocked = std::chrono::steady_clock::now();
      next = Second(tls, name, password);
      if (next != nullptr) {
        knocking = false;
        std::cout << "cheat: " << name << " is in Ember a second time, on "
                  << kNextPort << std::endl;
      } else if (knocked - started >= kKnocking) {
        knocking = false;
        std::cout << "cheat: the second instance turned " << name
                  << " away, as it's playing on the first" << std::endl;
      }
    }
    if (next != nullptr) {
      next->Poll();
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    const nanommo::protocol::Inventory& bag = connection->inventory();
    const auto in_hand = static_cast<uint32_t>(hand.worn());
    if (sword == 0) {
      if (bag.worn().contains(in_hand)) {
        sword = bag.worn().at(in_hand).item();
        std::cout << "cheat: " << name << " has " << Count(bag, sword)
                  << std::endl;
      }
      continue;
    }
    const nanommo::protocol::Trade& trade = connection->trade();
    if (trade.partner() != partner) {
      if (open) {
        // The bag may arrive a tick after the trade ends.
        const auto end = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - end <
               std::chrono::milliseconds(500)) {
          connection->Poll();
          std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        std::cout << "cheat: the trade's over, and " << name << " has "
                  << Count(connection->inventory(), sword) << std::endl;
        if (next == nullptr) {
          return 0;
        }
        // A change makes the second instance save its bag, sword included.
        connection.reset();
        nanommo::protocol::Place free;
        free.set_bag(FreeSlot(next->inventory()));
        next->Send(Move(hand, free));
        const auto put = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - put <
               std::chrono::milliseconds(500)) {
          next->Poll();
          std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        std::cout << "cheat: on " << kNextPort << ", " << name
                  << " still has its sword, and puts it in the bag"
                  << std::endl;
        next.reset();
        return Back(tls, name, password, sword);
      }
      // The partner may not be online yet.
      const auto now = std::chrono::steady_clock::now();
      if (now - asked >= std::chrono::seconds(1)) {
        nanommo::protocol::TradeAction ask;
        ask.set_ask(partner);
        connection->Send(Trading(ask));
        asked = now;
      }
      continue;
    }
    open = true;
    if (cheat == Cheat::kTake) {
      if (!ready && trade.theirs().bag_size() > 0) {
        nanommo::protocol::TradeAction yes;
        yes.set_ready(true);
        yes.set_revision(trade.revision());
        connection->Send(Trading(yes));
        ready = true;
        std::cout << "cheat: " << partner << " offers a sword, so " << name
                  << " is ready" << std::endl;
      }
      continue;
    }
    if (!offered) {
      if (!stowed) {
        nanommo::protocol::Place free;
        free.set_bag(FreeSlot(bag));
        connection->Send(Move(hand, free));
        stowed = true;
      } else if (const std::optional<uint32_t> slot = SlotOf(bag, sword)) {
        nanommo::protocol::TradeAction offer;
        offer.mutable_offer()->add_bag(*slot);
        connection->Send(Trading(offer));
        offered = slot;
        std::cout << "cheat: " << name << " offers its sword, from slot "
                  << *slot << std::endl;
      }
      continue;
    }
    if (ready || !trade.theirs().ready() || knocking) {
      continue;
    }
    nanommo::protocol::TradeAction yes;
    yes.set_ready(true);
    yes.set_revision(trade.revision());
    if (cheat == Cheat::kSwap) {
      if (!moved) {
        nanommo::protocol::Place from;
        from.set_bag(*offered);
        nanommo::protocol::Place to;
        to.set_bag(FreeSlot(bag));
        connection->Send(Move(from, to));
        moved = std::chrono::steady_clock::now();
        std::cout << "cheat: " << partner << " is ready, so " << name
                  << " moves the sword to slot " << to.bag() << std::endl;
      } else if (!bag.bag().contains(*offered)) {
        connection->Send(Trading(yes));
        ready = true;
        std::cout << "cheat: " << name << " is ready too" << std::endl;
      } else if (std::chrono::steady_clock::now() - *moved >
                 std::chrono::seconds(1)) {
        // The server refused the move.
        connection->Send(Trading(yes));
        ready = true;
        std::cout << "cheat: the sword's still in slot " << *offered << ", so "
                  << name << " is ready with it there" << std::endl;
      }
      continue;
    }
    connection->Send(Trading(yes));
    if (cheat == Cheat::kTwice) {
      ready = true;
      std::cout << "cheat: " << partner << " is ready, so " << name
                << " is ready too" << std::endl;
      continue;
    }
    // Disconnect before the next tick saves the bags.
    connection.reset();
    std::cout << "cheat: " << partner << " is ready, so " << name
              << " is ready too, and leaves at once" << std::endl;
    return Back(tls, name, password, sword);
  }
  std::cout << "cheat: the server closed the connection" << std::endl;
  return 0;
}

int Duel(Cheat cheat, const std::string& partner,
         std::unique_ptr<nanommo::Connection> connection) {
  const std::string named = cheat == Cheat::kStale ? "stale" : "duel";
  const auto says = cheat == Cheat::kStale ? kStale : kDrawn;
  nanommo::History history;
  uint32_t sequence = 0;
  int landed = 0;
  bool fought = false;
  std::chrono::steady_clock::time_point asked;
  std::chrono::steady_clock::time_point tick;
  std::chrono::steady_clock::time_point second;
  std::cout << std::fixed << std::setprecision(1);
  while (connection->connected()) {
    connection->Poll();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    const auto now = std::chrono::steady_clock::now();
    const nanommo::protocol::World& world = connection->world();
    const nanommo::protocol::Duel& duel = connection->duel();
    const std::vector<nanommo::protocol::Event> events =
        connection->TakeEvents();
    if (duel.state() != nanommo::protocol::DUEL_FIGHTING) {
      if (fought) {
        std::cout << "cheat: the duel's over, and " << landed
                  << (landed == 1 ? " blow" : " blows") << " landed"
                  << std::endl;
        return 0;
      }
      // Asking a partner who asked first accepts the duel.
      const bool waiting = duel.state() == nanommo::protocol::DUEL_ASKING ||
                           duel.state() == nanommo::protocol::DUEL_COUNTDOWN;
      if (!waiting && now - asked >= std::chrono::seconds(1)) {
        nanommo::protocol::Input ask;
        ask.mutable_duel()->set_ask(partner);
        connection->Send(ask);
        asked = now;
      }
      tick = now;
      continue;
    }
    fought = true;
    const uint32_t them = duel.opponent_id();
    const nanommo::protocol::Player* us = Us(world);
    const nanommo::protocol::Player* other = Player(world, them);
    if (us == nullptr || other == nullptr) {
      continue;
    }
    const auto sent = std::chrono::microseconds(world.sent());
    history.Record(them, sent, nanommo::PositionOf(*other));
    const auto away = [&](std::chrono::milliseconds ago) {
      const nanommo::Position then = *history.At(them, sent - ago);
      return std::hypot(then.x - nanommo::PositionOf(*us).x,
                        then.z - nanommo::PositionOf(*us).z);
    };
    for (const nanommo::protocol::Event& event : events) {
      if (event.kind() == nanommo::protocol::EVENT_HURT &&
          event.player() == them) {
        ++landed;
        std::cout << "cheat: a blow landed on " << partner << ", for "
                  << event.amount() << ", " << away({}) << " m away"
                  << std::endl;
      }
    }
    if (now >= tick) {
      tick += kTick;
      nanommo::protocol::Input input;
      input.set_target_player(them);
      input.set_attack(true);
      input.set_sequence(++sequence);
      connection->TellSeen(input);
      input.set_drawn((sent - says).count());
      connection->Send(input);
    }
    if (now - second >= std::chrono::seconds(1)) {
      second = now;
      std::cout << "cheat: " << named << " says it drew " << partner << " "
                << says.count() << " ms ago, " << away(says)
                << " m away then, and " << away({}) << " m away now"
                << std::endl;
    }
  }
  std::cout << "cheat: the server closed the connection" << std::endl;
  return 0;
}

// feed stands still and returns after dying, farm attacks it.
int War(Cheat cheat, const std::string& partner,
        std::unique_ptr<nanommo::Connection> connection) {
  const bool farming = cheat == Cheat::kFarm;
  const std::string ours = farming ? kFarmers : kFeeders;
  const std::string theirs = farming ? kFeeders : kFarmers;
  uint32_t sequence = 0;
  int kills = 0;
  bool dead = false;
  uint32_t score = 0;
  std::chrono::steady_clock::time_point asked;
  std::chrono::steady_clock::time_point tick;
  std::chrono::steady_clock::time_point started;
  std::cout << std::fixed << std::setprecision(1);
  while (connection->connected()) {
    connection->Poll();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    const auto now = std::chrono::steady_clock::now();
    const nanommo::protocol::Guild& guild = connection->guild();
    if (guild.war().enemy() != theirs) {
      if (now - asked >= std::chrono::seconds(1)) {
        nanommo::protocol::Input ask;
        if (guild.name().empty()) {
          ask.mutable_guild()->set_create(ours);
        } else {
          ask.mutable_guild()->set_war(theirs);
        }
        connection->Send(ask);
        asked = now;
      }
      started = now;
      continue;
    }
    const nanommo::protocol::World& world = connection->world();
    const nanommo::protocol::Player* us = Us(world);
    const nanommo::protocol::Player* them = Named(world, partner);
    if (us == nullptr || them == nullptr) {
      continue;
    }
    const double minutes =
        std::chrono::duration<double>(now - started).count() / 60;
    if (!farming) {
      const bool died = us->motion() == nanommo::protocol::MOTION_DEAD;
      if (died && world.respawn() == 0 && now >= tick) {
        nanommo::protocol::Input respawn;
        respawn.set_respawn(true);
        connection->Send(respawn);
        tick = now + std::chrono::seconds(1);
      } else if (!died && dead) {
        nanommo::protocol::Input back;
        *back.mutable_walk_to() =
            nanommo::ToProtocol(nanommo::PositionOf(*them));
        connection->Send(back);
        std::cout << "cheat: " << partner << " killed " << us->name()
                  << ", who walks back" << std::endl;
      }
      dead = died;
      continue;
    }
    if (now >= tick) {
      tick = now + kTick;
      nanommo::protocol::Input input;
      input.set_target_player(them->id());
      input.set_attack(true);
      input.set_sequence(++sequence);
      connection->TellSeen(input);
      connection->Send(input);
    }
    const bool killed = them->motion() == nanommo::protocol::MOTION_DEAD;
    if (killed && !dead) {
      ++kills;
      std::cout << "cheat: farm killed " << partner << ", " << kills
                << (kills == 1 ? " time" : " times") << " in " << minutes
                << " minutes" << std::endl;
    }
    dead = killed;
    if (guild.war().kills() != score) {
      score = guild.war().kills();
      std::cout << "cheat: after " << minutes << " minutes, the war's score is "
                << score << " to " << guild.war().enemy_kills() << ", "
                << score / minutes << " a minute" << std::endl;
    }
  }
  std::cout << "cheat: the server closed the connection" << std::endl;
  return 0;
}

constexpr std::pair<std::string_view, Cheat> kCheats[] = {
    {"walk", Cheat::kWalk},         {"speed", Cheat::kSpeed},
    {"teleport", Cheat::kTeleport}, {"reach", Cheat::kReach},
    {"fight", Cheat::kFight},       {"rapid", Cheat::kRapid},
    {"swing", Cheat::kSwing},       {"cancel", Cheat::kCancel},
    {"take", Cheat::kTake},         {"swap", Cheat::kSwap},
    {"run", Cheat::kRun},           {"twice", Cheat::kTwice},
    {"duel", Cheat::kDuel},         {"stale", Cheat::kStale},
    {"feed", Cheat::kFeed},         {"farm", Cheat::kFarm},
};

std::optional<Cheat> CheatNamed(std::string_view name) {
  for (const auto& [known, cheat] : kCheats) {
    if (known == name) {
      return cheat;
    }
  }
  return std::nullopt;
}

bool Trades(Cheat cheat) {
  return cheat == Cheat::kTake || cheat == Cheat::kSwap ||
         cheat == Cheat::kRun || cheat == Cheat::kTwice;
}

bool Duels(Cheat cheat) {
  return cheat == Cheat::kDuel || cheat == Cheat::kStale;
}

bool Wars(Cheat cheat) {
  return cheat == Cheat::kFeed || cheat == Cheat::kFarm;
}

bool Fights(Cheat cheat) {
  return cheat == Cheat::kReach || cheat == Cheat::kFight ||
         cheat == Cheat::kRapid || cheat == Cheat::kSwing ||
         cheat == Cheat::kCancel;
}

// Walks or fights with one player, and prints what the server allows.
class Solo {
 public:
  Solo(Cheat cheat, std::string named,
       std::unique_ptr<nanommo::Connection> connection)
      : cheat_(cheat),
        named_(std::move(named)),
        fights_(Fights(cheat)),
        connection_(std::move(connection)),
        start_(std::chrono::steady_clock::now()),
        tick_(start_),
        second_(start_) {}

  // Until the server closes the connection.
  void Run() {
    while (connection_->connected()) {
      connection_->Poll();
      const auto now = std::chrono::steady_clock::now();
      Listen(now);
      if (fights_) {
        PickTarget();
      }
      if (now >= tick_) {
        tick_ += kTick;
        Press(now);
        if (cheat_ == Cheat::kFight || cheat_ == Cheat::kRapid) {
          UseSkill();
        }
      }
      if (now - second_ >= std::chrono::seconds(1)) {
        second_ = now;
        Report(now);
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
  }

 private:
  using Time = std::chrono::steady_clock::time_point;

  double Seconds(Time now) const {
    return std::chrono::duration<double>(now - start_).count();
  }

  // Alternates 3 s of 1000 and 3 s of NaN, for which the server keeps the last
  // keys.
  std::optional<float> FarX(Time now) const {
    const auto ways = (now - start_) / kEachWay;
    if (ways % 2 != 0) {
      return std::nullopt;
    }
    return (ways / 2) % 2 == 0 ? 1000.0f : -1000.0f;
  }

  void Listen(Time now) {
    const nanommo::protocol::World& world = connection_->world();
    const nanommo::protocol::Player* us = Us(world);
    if (world.sent() != last_ && us != nullptr) {
      last_ = world.sent();
      speed_.Add(static_cast<double>(world.sent()) / 1e6, us->drawn_x(),
                 us->drawn_z());
    }
    for (const nanommo::protocol::Event& event : connection_->TakeEvents()) {
      if (event.kind() == nanommo::protocol::EVENT_HIT &&
          event.player() == world.you()) {
        hits_.Add(Seconds(now), event.amount());
        if (cheat_ == Cheat::kCancel) {
          TakeOff();
        }
      }
    }
    if (away_ && std::chrono::steady_clock::now() >= back_) {
      connection_->Send(Move(*away_, Hand()));
      away_.reset();
      ++sent_;
    }
  }

  static nanommo::protocol::Place Hand() {
    nanommo::protocol::Place hand;
    hand.set_worn(nanommo::items::SLOT_MAIN_HAND);
    return hand;
  }

  // For two ticks, so the server sees one without the weapon.
  void TakeOff() {
    const nanommo::protocol::Inventory& bag = connection_->inventory();
    const auto hand = static_cast<uint32_t>(nanommo::items::SLOT_MAIN_HAND);
    if (away_ || !bag.worn().contains(hand)) {
      return;
    }
    away_.emplace().set_bag(FreeSlot(bag));
    connection_->Send(Move(Hand(), *away_));
    back_ = std::chrono::steady_clock::now() + 2 * kTick;
    ++sent_;
  }

  void PickTarget() {
    const nanommo::protocol::World& world = connection_->world();
    const nanommo::protocol::Player* us = Us(world);
    const nanommo::protocol::Monster* picked = Monster(world, target_);
    if (us != nullptr && (picked == nullptr || picked->health() == 0)) {
      target_ = Pick(world, *us, cheat_ == Cheat::kReach ? 20.0f : 0.0f);
    }
  }

  void Press(Time now) {
    const int keys = cheat_ == Cheat::kSpeed ? 3 : 1;
    for (int i = 0; i < keys; ++i) {
      nanommo::protocol::Input input;
      if (cheat_ == Cheat::kTeleport) {
        input.set_x(
            FarX(now).value_or(std::numeric_limits<float>::quiet_NaN()));
        input.set_run(true);
      } else if (fights_) {
        input.set_target(target_);
        input.set_attack(target_ != 0);
      } else {
        input.set_x((now - start_) / kEachWay % 2 == 0 ? 1.0f : -1.0f);
        input.set_run(true);
      }
      input.set_sequence(++sequence_);
      connection_->TellSeen(input);
      connection_->Send(input);
      ++sent_;
    }
  }

  // Separate and unnumbered, like the client's.
  void UseSkill() {
    const nanommo::protocol::World& world = connection_->world();
    if (target_ == 0 || world.skills_size() == 0) {
      return;
    }
    const uint32_t skill = world.skills(0);
    const bool ready = !world.cooldowns().contains(skill);
    const int uses = cheat_ == Cheat::kRapid ? 10 : ready ? 1 : 0;
    for (int i = 0; i < uses; ++i) {
      nanommo::protocol::Input use;
      use.set_skill(skill);
      connection_->Send(use);
      ++sent_;
    }
  }

  void Report(Time now) {
    std::cout << "cheat: " << named_ << " sent " << std::exchange(sent_, 0)
              << " inputs a second, and " << std::fixed << std::setprecision(1);
    if (cheat_ == Cheat::kTeleport) {
      const std::optional<float> x = FarX(now);
      std::cout << "with x "
                << (!x          ? "not a number"
                    : *x > 0.0f ? "1000"
                                : "-1000")
                << " ";
    }
    if (fights_) {
      ReportFight(now);
    } else {
      std::cout << "ran " << speed_.MetresASecond() << " m/s";
    }
    std::cout << std::endl;
  }

  void ReportFight(Time now) const {
    const nanommo::protocol::World& world = connection_->world();
    const nanommo::protocol::Player* us = Us(world);
    const nanommo::protocol::Monster* picked = Monster(world, target_);
    if (picked != nullptr && us != nullptr) {
      std::cout << "is "
                << std::hypot(picked->drawn_x() - us->drawn_x(),
                              picked->drawn_z() - us->drawn_z())
                << " m from its monster, ";
    }
    const double seconds = Seconds(now);
    std::cout << "hits " << hits_.PerSecond(seconds) << " times a second, "
              << hits_.DamagePerSecond(seconds) << " damage a second";
  }

  Cheat cheat_;
  std::string named_;
  bool fights_;
  std::unique_ptr<nanommo::Connection> connection_;
  nanommo::Speedometer speed_;
  nanommo::Hits hits_;
  uint32_t sequence_ = 0;
  uint32_t target_ = 0;
  // Slot of the unequipped weapon, for cancel.
  std::optional<nanommo::protocol::Place> away_;
  Time back_;
  // Inputs since the last report.
  int sent_ = 0;
  // Time of the last snapshot.
  int64_t last_ = 0;
  Time start_;
  Time tick_;
  Time second_;
};

absl::StatusOr<std::unique_ptr<nanommo::Connection>> Join(
    asio::ssl::context& tls, const std::string& name,
    const std::string& password) {
  // The servers may still be starting.
  absl::StatusOr<std::string> token;
  for (int tries = 0; tries < 60; ++tries) {
    token = Enter(tls, name, password);
    if (token.ok()) {
      return nanommo::Connection::Create("localhost", kWorldPort, tls, *token,
                                         false);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
  }
  return absl::Status(
      token.status().code(),
      absl::StrCat(name, " couldn't enter: ", token.status().message()));
}

}  // namespace

int main(int argc, char** argv) {
  const std::optional<Cheat> cheat =
      argc == 4 || argc == 5 ? CheatNamed(argv[3]) : std::nullopt;
  if (!cheat ||
      (Trades(*cheat) || Duels(*cheat) || Wars(*cheat)) != (argc == 5)) {
    std::cerr << "usage: nanommo_cheat <name> <password> "
                 "<walk|speed|teleport|reach|fight|rapid|swing|cancel>\n"
                 "       nanommo_cheat <name> <password> "
                 "<take|swap|run|twice|duel|stale|feed|farm> <partner>\n";
    return 2;
  }
  const std::string name = argv[1];
  const std::string password = argv[2];
  absl::StatusOr<asio::ssl::context> tls =
      nanommo::ClientTls(nanommo::FileSetting("NANOMMO_TLS_CA", "tls/ca.crt"));
  if (!tls.ok()) {
    std::cerr << "cheat: " << tls.status() << "\n";
    return 1;
  }
  absl::StatusOr<std::unique_ptr<nanommo::Connection>> connection =
      Join(*tls, name, password);
  if (!connection.ok()) {
    std::cerr << "cheat: " << connection.status() << "\n";
    return 1;
  }
  std::cout << "cheat: " << name << " is in " << kWorld << ", trying "
            << argv[3] << std::endl;
  if (Trades(*cheat)) {
    return Trade(*tls, name, password, *cheat, argv[4], *std::move(connection));
  }
  if (Duels(*cheat)) {
    return Duel(*cheat, argv[4], *std::move(connection));
  }
  if (Wars(*cheat)) {
    return War(*cheat, argv[4], *std::move(connection));
  }
  Solo(*cheat, argv[3], *std::move(connection)).Run();
  std::cout << "cheat: the server closed the connection" << std::endl;
  return 0;
}
