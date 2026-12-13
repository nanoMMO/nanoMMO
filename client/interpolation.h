#ifndef NANOMMO_CLIENT_INTERPOLATION_H_
#define NANOMMO_CLIENT_INTERPOLATION_H_

#include <cstdint>
#include <deque>
#include <map>
#include <optional>

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Everyone but you, drawn a little in the past, between the two worlds from
/// the server on either side of that moment that each came in, so that they
/// move smoothly whenever the worlds come, as long as each next one has come
/// by then, and smoothly too when the server held one back from some worlds
/// in between.
class Interpolation {
 public:
  /// How far behind the server's clock we draw them: two of its ticks, so a
  /// world can come up to one tick late and still be there in time.
  static constexpr double kDelay = 0.1;

  /// How far past the newest world we carry them on, along the way they were
  /// going, when the next one's late or lost, before they wait for it.
  static constexpr double kMostAhead = 0.1;

  /// And how far past the last world one came in we carry on one the server
  /// holds back, for its budget, before it waits for its next.
  static constexpr double kMostHeld = 0.5;

  /// A world as it came, at the time on our clock, in seconds. More of a world
  /// we have, as its other parts come, fills it in, and keeps the time its
  /// first part came. Those it held back aren't where it has them, so they're
  /// left out of it.
  void Add(const protocol::World& world, double now);

  /// The newest world, with the players other than you, and the monsters,
  /// where they were kDelay ago on the server's clock.
  protocol::World Shown(const protocol::World& newest, double now) const;

  /// The time on the server's clock that we draw everyone else at, now, in
  /// microseconds, which each input says, so that a blow on a duel opponent
  /// is checked against where we drew them. Or 0 before any world has come.
  int64_t Drawn(double now) const;

 private:
  struct Place {
    float x = 0.0f;
    float z = 0.0f;
  };
  struct Snapshot {
    /// On the server's clock, in seconds.
    double sent = 0.0;
    /// How far our clock was ahead of the server's when it came.
    double ahead = 0.0;
    std::map<uint32_t, Place> players;
    std::map<uint32_t, Place> monsters;
  };
  /// The time on the server's clock to draw at, now.
  double Then(double now) const;

  /// Where the player or monster with the id was at then, from the
  /// snapshots it's in, those before `after` at or before then and the rest
  /// after it: between its last at or before then and its first after, or
  /// with none after, carried on the way it was going, at most `most` past
  /// its last. Or nothing, before it was in one.
  std::optional<Place> At(bool monster, uint32_t id, double then,
                          const std::deque<Snapshot>::const_iterator& after,
                          double most) const;

  std::deque<Snapshot> snapshots_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_INTERPOLATION_H_
