#include "client/net/interpolation.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "common/protocol/positions.h"

namespace nanommo {

namespace {

// A second of worlds.
constexpr std::size_t kMostSnapshots = 20;

// Four seconds of worlds, of which this many may come later than it waits for.
constexpr std::size_t kMostArrivals = 80;
constexpr std::size_t kMayBeLate = 2;
// In seconds, on top of what the worlds needed.
constexpr double kSpare = 0.004;
// The share of a second by which its clock goes faster or slower in one.
constexpr double kSlewing = 0.05;
// In seconds. Further off, it's another server's clock or a stall.
constexpr double kClockLeap = 0.25;

// The share of a wrong guess left after a second is e to the minus this.
constexpr float kPuttingRight = 12.0f;
// In meters. Further off, it wasn't a guess but a leap, such as a gate's.
constexpr float kMostWrong = 1.5f;
// In m/s, past what legs or a skill do.
constexpr float kLeap = 40.0f;
// In seconds without a frame, after which it starts afresh.
constexpr double kUnseen = 0.25;

// In meters, from the exact difference between the two.
float Mix(Coordinate a, Coordinate b, float share) {
  return a.metres() + (b - a) * share;
}

}  // namespace

void Interpolation::Add(const protocol::World& world, double now) {
  const double sent = static_cast<double>(world.sent()) / 1e6;
  if (!snapshots_.empty() && sent < snapshots_.back().sent) {
    return;
  }
  if (snapshots_.empty() || sent > snapshots_.back().sent) {
    arrivals_.push_back(
        {.gap = snapshots_.empty() ? 0.0 : sent - snapshots_.back().sent,
         .ahead = now - sent});
    if (arrivals_.size() > kMostArrivals) {
      arrivals_.pop_front();
    }
    snapshots_.push_back({.sent = sent});
    if (snapshots_.size() > kMostSnapshots) {
      snapshots_.pop_front();
    }
    behind_ = Behind(now);
    since_ = now;
    wanted_ = Wanted();
    if (arrivals_.size() < kMostSnapshots ||
        std::abs(wanted_ - behind_) > kClockLeap) {
      behind_ = wanted_;
    }
  }
  Snapshot& snapshot = snapshots_.back();
  const std::set<uint32_t> held(world.held_players().begin(),
                                world.held_players().end());
  const std::set<uint32_t> held_monsters(world.held_monsters().begin(),
                                         world.held_monsters().end());
  for (const protocol::Player& player : world.players()) {
    if (held.contains(player.id())) {
      snapshot.players.erase(player.id());
    } else {
      snapshot.players[player.id()] = PositionOf(player);
    }
  }
  for (const protocol::Monster& monster : world.monsters()) {
    if (held_monsters.contains(monster.id())) {
      snapshot.monsters.erase(monster.id());
    } else {
      snapshot.monsters[monster.id()] = PositionOf(monster);
    }
  }
}

double Interpolation::Behind(double now) const {
  const double most = kSlewing * std::max(now - since_, 0.0);
  return behind_ + std::clamp(wanted_ - behind_, -most, most);
}

double Interpolation::Delay(double now) const {
  return arrivals_.empty() ? 0.0 : Behind(now) - LeastAhead();
}

double Interpolation::LeastAhead() const {
  // It shows best how far apart the clocks are.
  return std::ranges::min(arrivals_, {}, &Arrival::ahead).ahead;
}

double Interpolation::Wanted() const {
  const double ahead = LeastAhead();
  if (arrivals_.size() < kMostSnapshots) {
    return ahead + kDelay;
  }
  // Until a world comes, the one before it is the newest there is to draw.
  std::vector<double> needed;
  needed.reserve(arrivals_.size());
  for (const Arrival& arrival : arrivals_) {
    needed.push_back(arrival.gap + arrival.ahead - ahead);
  }
  const auto late = needed.begin() + static_cast<std::ptrdiff_t>(kMayBeLate);
  std::ranges::nth_element(needed, late, std::greater<>());
  return ahead + std::clamp(*late + kSpare, kLeastDelay, kMostDelay);
}

int64_t Interpolation::Drawn(double now) const {
  if (snapshots_.empty()) {
    return 0;
  }
  return std::llround(Then(now) * 1e6);
}

std::optional<Interpolation::Place> Interpolation::At(
    bool monster, uint32_t id, double then,
    const std::deque<Snapshot>::const_iterator& after, double most) const {
  const auto places =
      [monster](
          const Snapshot& snapshot) -> const std::map<uint32_t, Position>& {
    return monster ? snapshot.monsters : snapshot.players;
  };
  const auto in = [&places, id](const Snapshot& snapshot) {
    return places(snapshot).contains(id);
  };
  const auto from =
      std::find_if(std::make_reverse_iterator(after), snapshots_.crend(), in);
  auto to = std::find_if(after, snapshots_.cend(), in);
  if (from == snapshots_.crend()) {
    if (to == snapshots_.cend()) {
      return std::nullopt;
    }
    // It comes in then, and waits there until it does.
    const Position& at = places(*to).at(id);
    return Place{.x = at.x.metres(),
                 .z = at.z.metres(),
                 .storey = at.storey,
                 .sent = to->sent};
  }
  auto start = from;
  if (to == snapshots_.cend()) {
    start = std::find_if(std::next(from), snapshots_.crend(), in);
    if (start == snapshots_.crend()) {
      const Position& at = places(*from).at(id);
      return Place{.x = at.x.metres(),
                   .z = at.z.metres(),
                   .storey = at.storey,
                   .alone = true,
                   .sent = from->sent};
    }
    to = std::prev(from.base());
  }
  const double gap = to->sent - start->sent;
  float share = static_cast<float>(
      std::min((then - start->sent) / gap, 1.0 + most / gap));
  const Position& a = places(*start).at(id);
  const Position& b = places(*to).at(id);
  const float distance = std::hypot(b.x - a.x, b.z - a.z);
  if (distance > kMostWrong && distance > kLeap * static_cast<float>(gap)) {
    share = share < 1.0f ? 0.0f : 1.0f;
  }
  return Place{.x = Mix(a.x, b.x, share),
               .z = Mix(a.z, b.z, share),
               .storey = share < 0.5f ? a.storey : b.storey,
               .guessed = share > 1.0f,
               .sent = to->sent};
}

Interpolation::Place Interpolation::Eased(Last& last, Place place,
                                          double now) const {
  const float seconds = static_cast<float>(now - last.at);
  if (last.at == 0.0 || now - last.at > kUnseen) {
    last = {.place = place, .at = now};
    return place;
  }
  if (seconds <= 0.0f) {
    return {.x = place.x + last.off_x,
            .z = place.z + last.off_z,
            .storey = place.storey};
  }
  float x = 0.0f;
  float z = 0.0f;
  if (last.place.guessed && place.sent != last.place.sent) {
    x = last.place.x + last.speed_x * seconds - place.x;
    z = last.place.z + last.speed_z * seconds - place.z;
    if (std::hypot(last.off_x + x, last.off_z + z) < kMostWrong) {
      last.off_x += x;
      last.off_z += z;
    } else {
      last.off_x = last.off_z = 0.0f;
    }
  }
  const float left = std::exp(-kPuttingRight * seconds);
  last.off_x *= left;
  last.off_z *= left;
  // Without the correction, which isn't their own speed.
  last.speed_x = (place.x - last.place.x + x) / seconds;
  last.speed_z = (place.z - last.place.z + z) / seconds;
  last.place = place;
  last.at = now;
  return {.x = place.x + last.off_x,
          .z = place.z + last.off_z,
          .storey = place.storey};
}

std::optional<Interpolation::Place> Interpolation::Draw(
    std::map<uint32_t, Last>& units, uint32_t id,
    const std::optional<Place>& place, double now) {
  const auto last = units.find(id);
  const bool drawn = last != units.end() && now - last->second.at <= kUnseen;
  if (!place && !drawn) {
    return std::nullopt;
  }
  // It stays where it was carried to, not back where it last came.
  if (drawn && (!place || place->alone)) {
    Place kept = last->second.place;
    kept.guessed = true;
    return Eased(last->second, kept, now);
  }
  return Eased(units[id], *place, now);
}

protocol::World Interpolation::Shown(const protocol::World& newest,
                                     double now) {
  protocol::World shown = newest;
  if (snapshots_.size() < 2) {
    return shown;
  }
  const double then = Then(now);
  const auto after = std::ranges::find_if(
      snapshots_, [then](const Snapshot& s) { return s.sent > then; });
  if (after == snapshots_.begin()) {
    return shown;
  }
  // The server can hold one back for several worlds.
  const std::set<uint32_t> held(newest.held_players().begin(),
                                newest.held_players().end());
  for (protocol::Player& player : *shown.mutable_players()) {
    if (player.id() == newest.you()) {
      continue;
    }
    const std::optional<Place> place =
        Draw(players_, player.id(),
             At(false, player.id(), then, after,
                held.contains(player.id()) ? kMostHeld : kMostAhead),
             now);
    if (place) {
      player.set_drawn_x(place->x);
      player.set_drawn_z(place->z);
      player.set_storey(place->storey);
    }
  }
  const std::set<uint32_t> held_monsters(newest.held_monsters().begin(),
                                         newest.held_monsters().end());
  for (protocol::Monster& monster : *shown.mutable_monsters()) {
    const std::optional<Place> place =
        Draw(monsters_, monster.id(),
             At(true, monster.id(), then, after,
                held_monsters.contains(monster.id()) ? kMostHeld : kMostAhead),
             now);
    if (place) {
      monster.set_drawn_x(place->x);
      monster.set_drawn_z(place->z);
      monster.set_storey(place->storey);
    }
  }
  for (std::map<uint32_t, Last>* units : {&players_, &monsters_}) {
    std::erase_if(*units, [now](const auto& entry) {
      return now - entry.second.at > kUnseen;
    });
  }
  return shown;
}

}  // namespace nanommo
