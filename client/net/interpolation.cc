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

// One second at 20 snapshots a second.
constexpr std::size_t kMostSnapshots = 20;

// Four seconds of arrivals. The delay ignores the kMayBeLate most delayed.
constexpr std::size_t kMostArrivals = 80;
constexpr std::size_t kMayBeLate = 2;
// Maximum slew of the drawn time, in seconds per second.
constexpr double kSlewing = 0.05;
// Seconds. A larger error means another server clock or a stall, and snaps.
constexpr double kClockLeap = 0.25;

// Decay rate of the extrapolation error, per second.
constexpr float kPuttingRight = 12.0f;
// Meters. Larger errors are teleports and snap.
constexpr float kMostWrong = 1.5f;
// m/s. Faster moves between two snapshots are teleports. A dash starts at up to
// 50 m/s, see CheckDash() in common/content/world.cc.
constexpr float kLeap = 60.0f;
// m/s. Faster ones slow down soon, and are carried on by kMostWrong at most.
constexpr float kSteady = 12.0f;
// Seconds without a draw before a unit's error state resets.
constexpr double kUnseen = 0.25;

// Meters. The difference is exact in millimeters before it becomes a float.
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
  // The quickest arrival had the least queueing.
  return std::ranges::min(arrivals_, {}, &Arrival::ahead).ahead;
}

std::optional<double> Interpolation::Wait() const {
  if (arrivals_.size() < kMostSnapshots) {
    return std::nullopt;
  }
  const double ahead = LeastAhead();
  // Each snapshot has to last until the next one arrives.
  std::vector<double> needed;
  needed.reserve(arrivals_.size());
  for (const Arrival& arrival : arrivals_) {
    needed.push_back(arrival.gap + arrival.ahead - ahead);
  }
  const auto late = needed.begin() + static_cast<std::ptrdiff_t>(kMayBeLate);
  std::ranges::nth_element(needed, late, std::greater<>());
  return *late;
}

double Interpolation::Wanted() const {
  const std::optional<double> wait = Wait();
  return LeastAhead() +
         (wait ? std::clamp(*wait + kSpare, kLeastDelay, kMostDelay) : kDelay);
}

int64_t Interpolation::Drawn(double now) const {
  if (snapshots_.empty()) {
    return 0;
  }
  return std::llround(Then(now) * 1e6);
}

std::optional<Interpolation::Place> Interpolation::At(
    bool monster, uint32_t id, double then,
    const std::deque<Snapshot>::const_iterator& after, double most,
    const WorldGround* ground) const {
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
    // First seen after `then`. Hold it at its first position.
    const Position& at = places(*to).at(id);
    return Place{.x = at.x.metres(),
                 .z = at.z.metres(),
                 .height = at.height.metres(),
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
                   .height = at.height.metres(),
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
  if (distance > kSteady * static_cast<float>(gap)) {
    share = std::min(share, 1.0f + kMostWrong / distance);
  }
  if (distance > kMostWrong && distance > kLeap * static_cast<float>(gap)) {
    share = share < 1.0f ? 0.0f : 1.0f;
  }
  const bool aloft =
      ground != nullptr && (Terrain::Aloft(a) || Terrain::Aloft(b));
  return Place{.x = Mix(a.x, b.x, share),
               .z = Mix(a.z, b.z, share),
               .height = aloft ? std::lerp(ground->At(a).Level(a),
                                           ground->At(b).Level(b), share)
                               : Mix(a.height, b.height, share),
               .storey = share < 0.5f ? a.storey : b.storey,
               .aloft = aloft,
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
  if (place.aloft != last.place.aloft) {
    // The heights of the two aren't comparable.
    last.place.height = place.height;
    last.off_height = 0.0f;
    last.speed_height = 0.0f;
  }
  if (seconds <= 0.0f) {
    return {.x = place.x + last.off_x,
            .z = place.z + last.off_z,
            .height = place.height + last.off_height,
            .storey = place.storey,
            .aloft = place.aloft};
  }
  float x = 0.0f;
  float z = 0.0f;
  float height = 0.0f;
  if (last.place.guessed && place.sent != last.place.sent) {
    x = last.place.x + last.speed_x * seconds - place.x;
    z = last.place.z + last.speed_z * seconds - place.z;
    height = last.place.height + last.speed_height * seconds - place.height;
    if (std::hypot(last.off_x + x, last.off_z + z) < kMostWrong) {
      last.off_x += x;
      last.off_z += z;
      last.off_height += height;
    } else {
      last.off_x = last.off_z = last.off_height = 0.0f;
    }
  }
  const float left = std::exp(-kPuttingRight * seconds);
  last.off_x *= left;
  last.off_z *= left;
  last.off_height *= left;
  // Velocity without the error correction.
  last.speed_x = (place.x - last.place.x + x) / seconds;
  last.speed_z = (place.z - last.place.z + z) / seconds;
  last.speed_height = (place.height - last.place.height + height) / seconds;
  last.place = place;
  last.at = now;
  return {.x = place.x + last.off_x,
          .z = place.z + last.off_z,
          .height = place.height + last.off_height,
          .storey = place.storey,
          .aloft = place.aloft};
}

std::optional<Interpolation::Place> Interpolation::Draw(
    std::map<uint32_t, Last>& units, uint32_t id,
    const std::optional<Place>& place, double now) {
  const auto last = units.find(id);
  const bool drawn = last != units.end() && now - last->second.at <= kUnseen;
  if (!place && !drawn) {
    return std::nullopt;
  }
  // Hold the extrapolated position instead of the older snapshot position.
  if (drawn && (!place || place->alone)) {
    Place kept = last->second.place;
    kept.guessed = true;
    return Eased(last->second, kept, now);
  }
  return Eased(units[id], *place, now);
}

protocol::World Interpolation::Shown(const protocol::World& newest, double now,
                                     const WorldGround* ground) {
  protocol::World shown = newest;
  strolls_.Show(shown, now);
  if (snapshots_.size() < 2) {
    return shown;
  }
  const double then = Then(now);
  const auto after = std::ranges::find_if(
      snapshots_, [then](const Snapshot& s) { return s.sent > then; });
  if (after == snapshots_.begin()) {
    return shown;
  }
  // A held unit can miss several snapshots in a row.
  const std::set<uint32_t> held(newest.held_players().begin(),
                                newest.held_players().end());
  for (protocol::Player& player : *shown.mutable_players()) {
    if (player.id() == newest.you()) {
      continue;
    }
    const std::optional<Place> place =
        Draw(players_, player.id(),
             At(false, player.id(), then, after,
                held.contains(player.id()) ? kMostHeld : kMostAhead, ground),
             now);
    if (place) {
      player.set_drawn_x(place->x);
      player.set_drawn_z(place->z);
      player.set_storey(place->storey);
      player.set_drawn_height(
          place->aloft
              ? std::max(place->height - ground->At(place->x, place->z)
                                             .Rest({.x = place->x,
                                                    .z = place->z,
                                                    .storey = place->storey}),
                         0.0f)
              : place->height);
    }
  }
  const std::set<uint32_t> held_monsters(newest.held_monsters().begin(),
                                         newest.held_monsters().end());
  for (protocol::Monster& monster : *shown.mutable_monsters()) {
    const std::optional<Place> place =
        Draw(monsters_, monster.id(),
             At(true, monster.id(), then, after,
                held_monsters.contains(monster.id()) ? kMostHeld : kMostAhead,
                nullptr),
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
