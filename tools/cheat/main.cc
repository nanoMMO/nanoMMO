// Breaks one of the client's rules at a time, as docs/networking.md lists.
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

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
// The world's second instance, which takes its players over in a deploy.
constexpr uint16_t kNextPort = 7877;
// Twice a lease's ten seconds.
constexpr auto kKnocking = std::chrono::seconds(20);
constexpr char kWorld[] = "Ember";
// The server's tick.
constexpr auto kTick = std::chrono::milliseconds(50);
constexpr auto kEachWay = std::chrono::seconds(3);
// How long before the newest world duel and stale say they drew it.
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

// Returns the token for the world.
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

// The live monster nearest to being `away` meters from us, or 0.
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

// Returns what main does.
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

// Null if the second instance turned them away.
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

// Returns what main does.
int Trade(asio::ssl::context& tls, const std::string& name,
          const std::string& password, Cheat cheat, const std::string& partner,
          std::unique_ptr<nanommo::Connection> connection) {
  nanommo::protocol::Place hand;
  hand.set_worn(nanommo::items::SLOT_MAIN_HAND);
  // 0 until the bag has come.
  uint32_t sword = 0;
  std::chrono::steady_clock::time_point asked;
  bool open = false;
  bool stowed = false;
  std::optional<uint32_t> offered;
  std::optional<std::chrono::steady_clock::time_point> moved;
  bool ready = false;
  // The second instance gets the lease once it runs out, hence the retries.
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
        // The bag can come a tick after the trade's end.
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
        // A move in the second instance makes it save its bag, sword and all.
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
      // The partner may not be in yet.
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
        // The server didn't move it.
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
    // Gone before the server's next tick saves the bags.
    connection.reset();
    std::cout << "cheat: " << partner << " is ready, so " << name
              << " is ready too, and leaves at once" << std::endl;
    return Back(tls, name, password, sword);
  }
  std::cout << "cheat: the server closed the connection" << std::endl;
  return 0;
}

// duel says kDrawn, as a client does, and stale says kStale.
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
      // Asking back a partner who asked first is a yes.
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
      input.set_seen(connection->whole());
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

// feed stands still and walks back after dying, and farm swings at them.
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
      input.set_seen(connection->whole());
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

}  // namespace

int main(int argc, char** argv) {
  const std::string usage =
      "usage: nanommo_cheat <name> <password> "
      "<walk|speed|teleport|reach|fight|rapid|swing|cancel>\n"
      "       nanommo_cheat <name> <password> "
      "<take|swap|run|twice|duel|stale|feed|farm> <partner>\n";
  if (argc != 4 && argc != 5) {
    std::cerr << usage;
    return 2;
  }
  const std::string name = argv[1];
  const std::string password = argv[2];
  const std::string named = argv[3];
  Cheat cheat = Cheat::kWalk;
  if (named == "walk") {
    cheat = Cheat::kWalk;
  } else if (named == "speed") {
    cheat = Cheat::kSpeed;
  } else if (named == "teleport") {
    cheat = Cheat::kTeleport;
  } else if (named == "reach") {
    cheat = Cheat::kReach;
  } else if (named == "fight") {
    cheat = Cheat::kFight;
  } else if (named == "rapid") {
    cheat = Cheat::kRapid;
  } else if (named == "swing") {
    cheat = Cheat::kSwing;
  } else if (named == "cancel") {
    cheat = Cheat::kCancel;
  } else if (named == "take") {
    cheat = Cheat::kTake;
  } else if (named == "swap") {
    cheat = Cheat::kSwap;
  } else if (named == "run") {
    cheat = Cheat::kRun;
  } else if (named == "twice") {
    cheat = Cheat::kTwice;
  } else if (named == "duel") {
    cheat = Cheat::kDuel;
  } else if (named == "stale") {
    cheat = Cheat::kStale;
  } else if (named == "feed") {
    cheat = Cheat::kFeed;
  } else if (named == "farm") {
    cheat = Cheat::kFarm;
  } else {
    std::cerr << usage;
    return 2;
  }
  const bool trades = cheat == Cheat::kTake || cheat == Cheat::kSwap ||
                      cheat == Cheat::kRun || cheat == Cheat::kTwice;
  const bool duels = cheat == Cheat::kDuel || cheat == Cheat::kStale;
  const bool wars = cheat == Cheat::kFeed || cheat == Cheat::kFarm;
  if ((trades || duels || wars) != (argc == 5)) {
    std::cerr << usage;
    return 2;
  }
  const bool fights = cheat == Cheat::kReach || cheat == Cheat::kFight ||
                      cheat == Cheat::kRapid || cheat == Cheat::kSwing ||
                      cheat == Cheat::kCancel;

  absl::StatusOr<asio::ssl::context> tls =
      nanommo::ClientTls(nanommo::FileSetting("NANOMMO_TLS_CA", "tls/ca.crt"));
  if (!tls.ok()) {
    std::cerr << "cheat: " << tls.status() << "\n";
    return 1;
  }
  // The servers may still be starting.
  absl::StatusOr<std::string> token;
  for (int tries = 0; tries < 60; ++tries) {
    token = Enter(*tls, name, password);
    if (token.ok()) {
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
  }
  if (!token.ok()) {
    std::cerr << "cheat: " << name << " couldn't enter: " << token.status()
              << "\n";
    return 1;
  }
  absl::StatusOr<std::unique_ptr<nanommo::Connection>> connection =
      nanommo::Connection::Create("localhost", kWorldPort, *tls, *token, false);
  if (!connection.ok()) {
    std::cerr << "cheat: " << connection.status() << "\n";
    return 1;
  }
  std::cout << "cheat: " << name << " is in " << kWorld << ", trying " << named
            << std::endl;
  if (trades) {
    return Trade(*tls, name, password, cheat, argv[4], *std::move(connection));
  }
  if (duels) {
    return Duel(cheat, argv[4], *std::move(connection));
  }
  if (wars) {
    return War(cheat, argv[4], *std::move(connection));
  }

  nanommo::Speedometer speed;
  nanommo::Hits hits;
  uint32_t sequence = 0;
  uint32_t target = 0;
  // Where cancel put its weapon.
  std::optional<nanommo::protocol::Place> away;
  std::chrono::steady_clock::time_point back;
  int sent = 0;
  int64_t last = 0;
  const auto start = std::chrono::steady_clock::now();
  auto tick = start;
  auto second = start;
  while ((*connection)->connected()) {
    (*connection)->Poll();
    const auto now = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(now - start).count();
    const nanommo::protocol::World& world = (*connection)->world();
    const nanommo::protocol::Player* us = Us(world);
    if (world.sent() != last && us != nullptr) {
      last = world.sent();
      speed.Add(static_cast<double>(world.sent()) / 1e6, us->drawn_x(),
                us->drawn_z());
    }
    for (const nanommo::protocol::Event& event : (*connection)->TakeEvents()) {
      if (event.kind() == nanommo::protocol::EVENT_HIT &&
          event.player() == world.you()) {
        hits.Add(seconds, event.amount());
        // Two ticks, for the server to see one without the weapon.
        const nanommo::protocol::Inventory& bag = (*connection)->inventory();
        const auto hand = static_cast<uint32_t>(nanommo::items::SLOT_MAIN_HAND);
        if (cheat == Cheat::kCancel && !away && bag.worn().contains(hand)) {
          nanommo::protocol::Place worn;
          worn.set_worn(nanommo::items::SLOT_MAIN_HAND);
          away.emplace();
          away->set_bag(FreeSlot(bag));
          (*connection)->Send(Move(worn, *away));
          back = std::chrono::steady_clock::now() + 2 * kTick;
          ++sent;
        }
      }
    }
    if (away && std::chrono::steady_clock::now() >= back) {
      nanommo::protocol::Place worn;
      worn.set_worn(nanommo::items::SLOT_MAIN_HAND);
      (*connection)->Send(Move(*away, worn));
      away.reset();
      ++sent;
    }
    if (fights && us != nullptr) {
      const nanommo::protocol::Monster* picked = Monster(world, target);
      if (picked == nullptr || picked->health() == 0) {
        target = Pick(world, *us, cheat == Cheat::kReach ? 20.0f : 0.0f);
      }
    }
    const auto ways = (now - start) / kEachWay;
    const bool east = ways % 2 == 0;
    // Three seconds each of 1000 and of NaN, which leaves the last keys.
    const bool number = ways % 2 == 0;
    const float far_x = (ways / 2) % 2 == 0 ? 1000.0f : -1000.0f;
    if (now >= tick) {
      tick += kTick;
      const int keys = cheat == Cheat::kSpeed ? 3 : 1;
      for (int i = 0; i < keys; ++i) {
        nanommo::protocol::Input input;
        if (cheat == Cheat::kTeleport) {
          input.set_x(number ? far_x : std::numeric_limits<float>::quiet_NaN());
          input.set_run(true);
        } else if (fights) {
          input.set_target(target);
          input.set_attack(target != 0);
        } else {
          input.set_x(east ? 1.0f : -1.0f);
          input.set_run(true);
        }
        input.set_sequence(++sequence);
        input.set_seen((*connection)->whole());
        (*connection)->Send(input);
        ++sent;
      }
      // On its own and unnumbered, as the client sends one.
      const bool skills = cheat == Cheat::kFight || cheat == Cheat::kRapid;
      if (skills && target != 0 && world.skills_size() > 0) {
        const uint32_t skill = world.skills(0);
        const bool ready = !world.cooldowns().contains(skill);
        const int uses = cheat == Cheat::kRapid            ? 10
                         : cheat == Cheat::kFight && ready ? 1
                                                           : 0;
        for (int i = 0; i < uses; ++i) {
          nanommo::protocol::Input use;
          use.set_skill(skill);
          (*connection)->Send(use);
          ++sent;
        }
      }
    }
    if (now - second >= std::chrono::seconds(1)) {
      second = now;
      std::cout << "cheat: " << named << " sent " << sent
                << " inputs a second, and ";
      if (cheat == Cheat::kTeleport) {
        std::cout << "with x "
                  << (number ? (far_x > 0 ? "1000" : "-1000") : "not a number")
                  << " ran ";
      }
      std::cout << std::fixed << std::setprecision(1);
      if (!fights) {
        std::cout << (cheat == Cheat::kTeleport ? "" : "ran ")
                  << speed.MetresASecond() << " m/s";
      } else {
        const nanommo::protocol::Monster* picked = Monster(world, target);
        if (picked != nullptr && us != nullptr) {
          std::cout << "is "
                    << std::hypot(picked->drawn_x() - us->drawn_x(),
                                  picked->drawn_z() - us->drawn_z())
                    << " m from its monster, ";
        }
        std::cout << "hits " << hits.PerSecond(seconds) << " times a second, "
                  << hits.DamagePerSecond(seconds) << " damage a second";
      }
      std::cout << std::endl;
      sent = 0;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  std::cout << "cheat: the server closed the connection" << std::endl;
  return 0;
}
