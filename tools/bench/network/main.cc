// The world's own code and the client's, with a link in memory that delays and
// loses datagrams, on a clock that runs as fast as it can.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"

#include "client/net/interpolation.h"
#include "common/content/content.h"
#include "common/content/world.h"
#include "common/protocol/parts.h"
#include "common/terrain/terrain.h"
#include "server/net/budget.h"
#include "server/net/interest.h"
#include "server/net/remembered.h"
#include "server/net/serialized.h"
#include "server/net/shown.h"
#include "server/world/monsters.h"
#include "server/world/world.h"
#include "tools/bot/follow.h"

namespace nanommo {
namespace {

constexpr std::chrono::milliseconds kTick{50};
constexpr double kTickSeconds = 0.05;
constexpr double kFrame = 1.0 / 60.0;
// In seconds, left out while the clients settle.
constexpr double kWarmUp = 3.0;
constexpr uint32_t kFirstId = 500;
// In meters each way.
constexpr float kField = 35.0f;
constexpr uint32_t kMonsters = 40;
constexpr double kEpoch = 1000.0;
// In seconds, when TCP sends a lost input again.
constexpr double kResend = 0.2;

struct Link {
  const char* name = "";
  // In seconds, each way.
  double delay = 0.0;
  double jitter = 0.0;
  double loss = 0.0;
};

struct Where {
  float x = 0.0f;
  float z = 0.0f;
};

// Where all were at each tick, to compare what's drawn with.
class Truth {
 public:
  void Record(double at, const World& world) {
    Moment moment{.at = at};
    for (const auto& [id, player] : world.players()) {
      moment.players[id] = {player.x.metres(), player.z.metres()};
    }
    for (const auto& [id, monster] : world.monsters()) {
      moment.monsters[id] = {monster.x.metres(), monster.z.metres()};
    }
    moments_.push_back(std::move(moment));
    if (moments_.size() > 40) {
      moments_.pop_front();
    }
  }

  std::optional<Where> At(bool monster, uint32_t id, double at) const {
    const auto after = std::ranges::find_if(
        moments_, [at](const Moment& moment) { return moment.at >= at; });
    if (after == moments_.end() || after == moments_.begin()) {
      return std::nullopt;
    }
    const auto before = std::prev(after);
    const auto& units = monster ? after->monsters : after->players;
    const auto& were = monster ? before->monsters : before->players;
    const auto to = units.find(id);
    const auto from = were.find(id);
    if (to == units.end() || from == were.end()) {
      return std::nullopt;
    }
    const auto share =
        static_cast<float>((at - before->at) / (after->at - before->at));
    return Where{from->second.x + (to->second.x - from->second.x) * share,
                 from->second.z + (to->second.z - from->second.z) * share};
  }

 private:
  struct Moment {
    double at = 0.0;
    absl::flat_hash_map<uint32_t, Where> players;
    absl::flat_hash_map<uint32_t, Where> monsters;
  };
  std::deque<Moment> moments_;
};

struct Scores {
  std::vector<float> speed_errors;
  std::vector<float> place_errors;
  std::vector<float> slips;
  std::vector<float> behind;
};

class Client {
 public:
  Client(uint32_t id, double phase, bool watched)
      : id_(id),
        next_frame_(kEpoch + phase * kFrame),
        next_input_(kEpoch + phase * kTickSeconds),
        watched_(watched) {}

  void Take(double at, int64_t sent, std::size_t parts, std::string datagram) {
    inbox_.emplace(at, Datagram{sent, parts, std::move(datagram)});
  }

  void TellSeen(double now, Remembered& remembered) {
    while (!seen_.empty() && seen_.front().first <= now) {
      for (const int64_t world : seen_.front().second) {
        remembered.Heard(world);
      }
      seen_.pop_front();
    }
  }

  void Run(double until, const Link& link, std::mt19937& random,
           const Truth& truth, Scores& scores) {
    while (next_frame_ < until) {
      const double now = next_frame_;
      next_frame_ += watched_ ? kFrame : kTickSeconds;
      while (!inbox_.empty() && inbox_.begin()->first <= now) {
        Read(inbox_.begin()->second);
        inbox_.erase(inbox_.begin());
      }
      if (now >= next_input_) {
        next_input_ += kTickSeconds;
        std::uniform_real_distribution<double> chance;
        const double late = chance(random) < link.loss ? kResend : 0.0;
        double at = now + link.delay + chance(random) * link.jitter + late;
        if (!seen_.empty()) {
          at = std::max(at, seen_.back().first);
        }
        seen_.emplace_back(at, std::exchange(wholes_, {}));
      }
      if (watched_ && parts_.whole() != 0) {
        Watch(now, truth, scores);
      }
    }
  }

 private:
  struct Datagram {
    int64_t sent = 0;
    std::size_t parts = 0;
    std::string bytes;
  };
  struct Drawn {
    double at = 0.0;
    Where where;
  };

  // The ones nobody watches tell which worlds came whole, and no more.
  void Read(const Datagram& datagram) {
    if (watched_) {
      protocol::World part;
      if (part.ParseFromString(datagram.bytes)) {
        parts_.Add(part);
      }
    }
    if (datagram.sent >= newest_ && ++came_[datagram.sent] == datagram.parts) {
      wholes_.push_back(datagram.sent);
    }
    newest_ = std::max(newest_, datagram.sent);
    came_.erase(came_.begin(), came_.lower_bound(newest_));
  }

  void Watch(double now, const Truth& truth, Scores& scores) {
    const protocol::World world = parts_.world();
    smooth_.Add(world, now);
    const protocol::World shown = smooth_.Shown(world, now);
    const double then = static_cast<double>(smooth_.Drawn(now)) / 1e6;
    const bool scored = now > kEpoch + kWarmUp;
    if (scored) {
      scores.behind.push_back(static_cast<float>(now - then));
      scores.slips.push_back(
          static_cast<float>(std::abs((then - then_) / (now - now_) - 1.0)));
    }
    then_ = then;
    now_ = now;
    const auto look = [&](bool monster, const auto& unit) {
      const Where at{unit.drawn_x(), unit.drawn_z()};
      Drawn& last = drawn_[uint64_t{monster} << 32 | unit.id()];
      const auto true_at = truth.At(monster, unit.id(), then);
      const auto true_before = truth.At(monster, unit.id(), then - kFrame);
      if (scored && now - last.at < 1.5 * kFrame && true_at && true_before) {
        const auto seconds = static_cast<float>(kFrame);
        const Where speed{(at.x - last.where.x) / seconds,
                          (at.z - last.where.z) / seconds};
        const Where true_speed{(true_at->x - true_before->x) / seconds,
                               (true_at->z - true_before->z) / seconds};
        if (std::hypot(speed.x, speed.z) > 0.3f ||
            std::hypot(true_speed.x, true_speed.z) > 0.3f) {
          scores.speed_errors.push_back(
              std::hypot(speed.x - true_speed.x, speed.z - true_speed.z));
          scores.place_errors.push_back(
              std::hypot(at.x - true_at->x, at.z - true_at->z));
        }
      }
      last = {.at = now, .where = at};
    };
    for (const protocol::Player& player : shown.players()) {
      if (player.id() != id_) {
        look(false, player);
      }
    }
    for (const protocol::Monster& monster : shown.monsters()) {
      look(true, monster);
    }
  }

  uint32_t id_;
  double next_frame_;
  double next_input_;
  bool watched_;
  Parts parts_;
  Interpolation smooth_;
  std::multimap<double, Datagram> inbox_;
  std::map<int64_t, std::size_t> came_;
  int64_t newest_ = 0;
  std::vector<int64_t> wholes_;
  std::deque<std::pair<double, std::vector<int64_t>>> seen_;
  double then_ = 0.0;
  double now_ = 0.0;
  absl::flat_hash_map<uint64_t, Drawn> drawn_;
};

// A leader runs about, and the rest keep up beside them, as the bots of a town
// do. One in five fights the monsters it comes past instead.
class Crowd {
 public:
  Crowd(World& world, const ItemTable& items, uint32_t size, bool stops)
      : world_(world), stops_(stops), states_(size) {
    for (uint32_t i = 0; i < size; ++i) {
      const Place place = FollowPlace(i, 0.0f, 0.0f);
      Player player{.name = absl::StrCat("walker_", i), .faction = 1};
      player.x = place.x;
      player.z = place.z;
      player.experience = 5000 + 37 * i;
      player.health = 200;
      player.invincible = true;
      player.looks.emplace();
      player.looks->set_skin(i % 8);
      player.looks->set_hair(i % 7);
      player.looks->set_hair_color(i % 5);
      for (const uint32_t item : {1u, 8u, 9u, 10u, 34u + i % 4}) {
        items::Stack stack;
        stack.set_item(item);
        stack.set_count(1);
        player.inventory.Wear(items, stack);
      }
      world.Join(kFirstId + i, std::move(player));
    }
  }

  void Steer(int tick) {
    const Player& leader = world_.players().at(kFirstId);
    const float dx = to_.x - leader.x.metres();
    const float dz = to_.z - leader.z.metres();
    const bool standing = stops_ && tick % 160 < 60;
    if (std::hypot(dx, dz) < 2.0f || tick % 400 == 0) {
      std::uniform_real_distribution<float> place(-kField, kField);
      do {
        to_ = {place(random_), place(random_)};
      } while (!Clear(leader.x.metres(), leader.z.metres()));
    }
    world_.SetInput(kFirstId, standing ? 0.0f : dx, standing ? 0.0f : dz, true);
    for (uint32_t i = 1; i < states_.size(); ++i) {
      const uint32_t id = kFirstId + i;
      const Player& walker = world_.players().at(id);
      if (i % 5 == 0 && Fight(id, walker)) {
        continue;
      }
      const protocol::Input keys = KeepUp(
          states_[i], FollowPlace(i, leader.x.metres(), leader.z.metres()),
          walker.x.metres(), walker.z.metres(), leader.motion == Motion::kRun);
      world_.SetInput(id, keys.x(), keys.z(), keys.run());
    }
  }

 private:
  bool Clear(float x, float z) const {
    const float distance = std::hypot(to_.x - x, to_.z - z);
    for (float share = 0.0f; share < 1.0f; share += 0.5f / distance) {
      if (!world_.terrain().Walkable(x + (to_.x - x) * share,
                                     z + (to_.z - z) * share)) {
        return false;
      }
    }
    return distance > 10.0f;
  }

  bool Fight(uint32_t id, const Player& walker) {
    uint32_t nearest = 0;
    float least = 15.0f;
    for (const auto& [monster_id, monster] : world_.monsters()) {
      const float distance =
          std::hypot(monster.x - walker.x, monster.z - walker.z);
      if (distance < least && monster.motion != Motion::kDead) {
        nearest = monster_id;
        least = distance;
      }
    }
    if (nearest == 0) {
      return false;
    }
    const Monster& monster = world_.monsters().at(nearest);
    world_.Pick(id, nearest);
    const bool there = least < 2.0f;
    world_.SetInput(id, there ? 0.0f : monster.x - walker.x,
                    there ? 0.0f : monster.z - walker.z, true, there);
    return true;
  }

  World& world_;
  bool stops_;
  std::vector<KeepingUp> states_;
  std::mt19937 random_{7};
  Where to_;
};

double Share(std::vector<float>& values, double share) {
  if (values.empty()) {
    return 0.0;
  }
  const auto at =
      values.begin() + static_cast<std::ptrdiff_t>(share * (values.size() - 1));
  std::ranges::nth_element(values, at);
  return *at;
}

double Over(const std::vector<float>& values, float limit) {
  return values.empty()
             ? 0.0
             : 100.0 *
                   static_cast<double>(std::ranges::count_if(
                       values,
                       [limit](float value) { return value > limit; })) /
                   static_cast<double>(values.size());
}

void Measure(std::shared_ptr<const Content> content, uint32_t size, bool stops,
             double seconds, const Link& link) {
  using Clock = std::chrono::steady_clock;
  World world(1, Terrain(1, PlainShape(content->world)), content);
  for (uint32_t i = 0; i < kMonsters; ++i) {
    const Place place = FollowPlace(16 * i, 0.0f, 0.0f);
    auto kind = content->monsters.kinds.begin();
    std::advance(kind, i % 4);
    world.Spawn(MonsterOf(kind->second, place.x, place.z));
  }
  Crowd crowd(world, content->items, size, stops);
  std::mt19937 random(3);
  std::uniform_real_distribution<double> chance;
  std::vector<Client> clients;
  for (uint32_t i = 0; i < size; ++i) {
    clients.emplace_back(kFirstId + i, chance(random), i % (size / 4) == 0);
  }
  std::map<uint32_t, Remembered> remembered;
  Views views;
  Truth truth;
  Scores scores;
  Tally tally;
  Clock::duration serializing{0};
  Clock::duration choosing{0};
  Clock::duration splitting{0};
  std::size_t bytes = 0;
  std::size_t own_bytes = 0;
  std::size_t datagrams = 0;
  int ticks = 0;
  for (int tick = 0; tick * kTickSeconds < seconds; ++tick) {
    const double now = kEpoch + tick * kTickSeconds;
    crowd.Steer(tick);
    world.Step(kTick);
    truth.Record(now, world);
    const bool counted = now >= kEpoch + kWarmUp;
    if (!counted) {
      tally = {};
    }
    ticks += counted ? 1 : 0;
    const auto start = Clock::now();
    Units units;
    for (const auto& [id, player] : world.players()) {
      units.emplace(id, Serialize(id, player, "PleaseSubscribe"));
    }
    for (const auto& [id, monster] : world.monsters()) {
      units.emplace(kMonsterKeys + id, Serialize(id, monster));
    }
    views.Fill(world.players(), world.monsters(), {});
    serializing += counted ? Clock::now() - start : Clock::duration{0};
    const auto sent = static_cast<int64_t>(std::llround(now * 1e6));
    for (const auto& [cell, view] : views) {
      const Position middle = MiddleOf(cell);
      const Origin origin{.x_cm = middle.x.centimetres(),
                          .z_cm = middle.z.centimetres()};
      const std::vector<const Serialized*> in_view = UnitsIn(view, units);
      for (const uint32_t id : view.here) {
        Client& client = clients[id - kFirstId];
        const Player& player = world.players().at(id);
        const auto from = Clock::now();
        Remembered& known = remembered[id];
        client.TellSeen(now, known);
        known.Start(sent, 1);
        const Chosen chosen =
            Choose(known, in_view, id, player, origin, kBudget, true, tally);
        const auto chose = Clock::now();
        protocol::World you =
            YouIn(id, player, 1, 0, static_cast<uint32_t>(tick), middle);
        you.set_changes(chosen.changes);
        const std::string own = you.SerializeAsString();
        const auto wrote = Clock::now();
        const std::vector<std::string> parts =
            Split(chosen.pieces, origin, sent, own.size());
        const auto split = Clock::now();
        for (const std::string& part : parts) {
          if (counted) {
            bytes += part.size() + own.size();
            own_bytes += own.size();
            ++datagrams;
          }
          if (chance(random) >= link.loss) {
            client.Take(now + link.delay + chance(random) * link.jitter, sent,
                        parts.size(), part + own);
          }
        }
        if (counted) {
          choosing += chose - from;
          splitting += split - wrote;
        }
      }
    }
    for (Client& client : clients) {
      client.Run(now + kTickSeconds, link, random, truth, scores);
    }
  }
  const double worlds = static_cast<double>(ticks) * size;
  const auto per_tick = [ticks](Clock::duration spent) {
    return std::chrono::duration<double, std::milli>(spent).count() / ticks;
  };
  std::printf(
      "%4u %-6s %-14s | %6.1f KB/s, %5.2f datagrams, own %4.0f B, whole %5.1f "
      "moved %5.1f still %5.1f held %5.1f | ms a tick: serialize %.2f "
      "choose %.2f split %.2f | off by over 1 m/s %5.2f%%, p99 %5.2f m/s, "
      "place p99 %5.1f cm | behind %3.0f ms, clock slips p99 %4.1f%%\n",
      size, stops ? "stops" : "moves", link.name, bytes / worlds * 20 / 1000,
      datagrams / worlds,
      own_bytes / std::max(1.0, static_cast<double>(datagrams)),
      tally.whole / worlds, tally.moved / worlds, tally.still / worlds,
      tally.held / worlds, per_tick(serializing), per_tick(choosing),
      per_tick(splitting), Over(scores.speed_errors, 1.0f),
      Share(scores.speed_errors, 0.99),
      100.0 * Share(scores.place_errors, 0.99),
      1000.0 * Share(scores.behind, 0.5), 100.0 * Share(scores.slips, 0.99));
  std::fflush(stdout);
}

}  // namespace
}  // namespace nanommo

int main(int argc, char* argv[]) {
  int size = 106;
  int seconds = 30;
  if (argc < 2 || argc > 4 ||
      (argc > 2 && (!absl::SimpleAtoi(argv[2], &size) || size < 4)) ||
      (argc > 3 && (!absl::SimpleAtoi(argv[3], &seconds) || seconds < 5))) {
    std::cerr << "usage: nanommo_network_bench <content> [walkers] [seconds]\n";
    return 1;
  }
  const absl::StatusOr<nanommo::Content> read = nanommo::ReadContent(argv[1]);
  if (!read.ok()) {
    std::cerr << "nanommo network bench: " << read.status() << "\n";
    return 1;
  }
  const auto content = std::make_shared<const nanommo::Content>(*read);
  for (const nanommo::Link& link :
       {nanommo::Link{.name = "lan", .delay = 0.0005, .jitter = 0.002},
        nanommo::Link{.name = "50 ms", .delay = 0.025, .jitter = 0.005},
        nanommo::Link{
            .name = "50 ms, 2%", .delay = 0.025, .jitter = 0.005, .loss = 0.02},
        nanommo::Link{
            .name = "50 ms, 5%", .delay = 0.025, .jitter = 0.005, .loss = 0.05},
        nanommo::Link{.name = "jitter, 5%",
                      .delay = 0.025,
                      .jitter = 0.05,
                      .loss = 0.05}}) {
    nanommo::Measure(content, static_cast<uint32_t>(size), false, seconds,
                     link);
  }
  nanommo::Measure(content, static_cast<uint32_t>(size), true, seconds,
                   {.name = "lan", .delay = 0.0005, .jitter = 0.002});
  return 0;
}
