#include "client/net/interpolation.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <utility>

#include "common/protocol/positions.h"

namespace nanommo {

namespace {

// A second of worlds, which is plenty to draw from, and to learn the clocks
// from.
constexpr std::size_t kMostSnapshots = 20;

// From a to b, by the share of the way from one to the other, in metres, from
// the exact difference between the two.
float Mix(Coordinate a, Coordinate b, float share) {
  return a.metres() + (b - a) * share;
}

}  // namespace

void Interpolation::Add(const protocol::World& world, double now) {
  const double sent = static_cast<double>(world.sent()) / 1e6;
  // A part of an older world came late, and is no use now.
  if (!snapshots_.empty() && sent < snapshots_.back().sent) {
    return;
  }
  if (snapshots_.empty() || sent > snapshots_.back().sent) {
    snapshots_.push_back({.sent = sent, .ahead = now - sent});
    if (snapshots_.size() > kMostSnapshots) {
      snapshots_.pop_front();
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

double Interpolation::Then(double now) const {
  // The world that took least to come shows best how far apart the clocks
  // are: the others were held up on the way by that much more.
  double ahead = std::numeric_limits<double>::infinity();
  for (const Snapshot& snapshot : snapshots_) {
    ahead = std::min(ahead, snapshot.ahead);
  }
  return now - ahead - kDelay;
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
  // Its last snapshot at or before then, and its first after.
  const auto from =
      std::find_if(std::make_reverse_iterator(after), snapshots_.crend(), in);
  if (from == snapshots_.crend()) {
    return std::nullopt;
  }
  auto to = std::find_if(after, snapshots_.cend(), in);
  auto start = from;
  if (to == snapshots_.cend()) {
    // With none after then, its last two carry it on.
    start = std::find_if(std::next(from), snapshots_.crend(), in);
    if (start == snapshots_.crend()) {
      const Position& at = places(*from).at(id);
      return Place{.x = at.x.metres(), .z = at.z.metres()};
    }
    to = std::prev(from.base());
  }
  const double gap = to->sent - start->sent;
  const float share = static_cast<float>(
      std::min((then - start->sent) / gap, 1.0 + most / gap));
  const Position& a = places(*start).at(id);
  const Position& b = places(*to).at(id);
  return Place{.x = Mix(a.x, b.x, share), .z = Mix(a.z, b.z, share)};
}

protocol::World Interpolation::Shown(const protocol::World& newest,
                                     double now) const {
  protocol::World shown = newest;
  if (snapshots_.size() < 2) {
    return shown;
  }
  const double then = Then(now);
  // The first snapshot after then. With none, the next world is late or
  // lost, and each unit's last two carry it on, kMostAhead at most.
  const auto after = std::ranges::find_if(
      snapshots_, [then](const Snapshot& s) { return s.sent > then; });
  if (after == snapshots_.begin()) {
    return shown;
  }
  // Each between the snapshots it's in, which for one the server's held back
  // can be several worlds apart, and that one, with none after then, is
  // carried on for longer, kMostHeld, as its next world can be a while.
  const std::set<uint32_t> held(newest.held_players().begin(),
                                newest.held_players().end());
  for (protocol::Player& player : *shown.mutable_players()) {
    if (player.id() == newest.you()) {
      continue;
    }
    const std::optional<Place> place =
        At(false, player.id(), then, after,
           held.contains(player.id()) ? kMostHeld : kMostAhead);
    if (place) {
      player.set_drawn_x(place->x);
      player.set_drawn_z(place->z);
    }
  }
  const std::set<uint32_t> held_monsters(newest.held_monsters().begin(),
                                         newest.held_monsters().end());
  for (protocol::Monster& monster : *shown.mutable_monsters()) {
    const std::optional<Place> place =
        At(true, monster.id(), then, after,
           held_monsters.contains(monster.id()) ? kMostHeld : kMostAhead);
    if (place) {
      monster.set_drawn_x(place->x);
      monster.set_drawn_z(place->z);
    }
  }
  return shown;
}

}  // namespace nanommo
