#ifndef NANOMMO_CLIENT_NET_INTERPOLATION_H_
#define NANOMMO_CLIENT_NET_INTERPOLATION_H_

#include <cstdint>
#include <deque>
#include <map>
#include <optional>

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"

namespace nanommo {

/// Everyone but you, drawn a little in the past between the server worlds
/// either side of that moment, which keeps them smooth however worlds arrive,
/// as long as the next has come, and when the server left them out of some.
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

  /// A world as it came, at the time on our clock in seconds. Later parts fill
  /// it in and keep the time its first part came, while figures the server held
  /// back are left out, as their places in it are stale.
  void Add(const protocol::World& world, double now);

  /// The newest world, with the players other than you, and the monsters,
  /// drawn where they were kDelay ago on the server's clock.
  protocol::World Shown(const protocol::World& newest, double now) const;

  /// The time on the server's clock that we draw everyone else at, now, in
  /// microseconds, which each input says, so that a blow on a duel opponent
  /// is checked against where we drew them. Or 0 before any world has come.
  int64_t Drawn(double now) const;

 private:
  /// Where to draw a unit, in metres.
  struct Place {
    float x = 0.0f;
    float z = 0.0f;
  };
  struct Snapshot {
    /// On the server's clock, in seconds.
    double sent = 0.0;
    /// How far our clock was ahead of the server's when it came.
    double ahead = 0.0;
    std::map<uint32_t, Position> players;
    std::map<uint32_t, Position> monsters;
  };
  /// The time on the server's clock to draw at, now.
  double Then(double now) const;

  /// Where the player or monster with the id was at then, between its last
  /// snapshot by then and its first from `after` on. With none after it carries
  /// on for up to `most`, and it's std::nullopt before its first.
  std::optional<Place> At(bool monster, uint32_t id, double then,
                          const std::deque<Snapshot>::const_iterator& after,
                          double most) const;

  std::deque<Snapshot> snapshots_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_INTERPOLATION_H_
