#ifndef NANOMMO_CLIENT_NET_INTERPOLATION_H_
#define NANOMMO_CLIENT_NET_INTERPOLATION_H_

#include <cstdint>
#include <deque>
#include <map>
#include <optional>

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"

namespace nanommo {

/// Draws the others a little in the past, between two worlds.
class Interpolation {
 public:
  /// In seconds, two of the server's ticks.
  static constexpr double kDelay = 0.1;

  /// In seconds past the newest world.
  static constexpr double kMostAhead = 0.1;

  /// In seconds past the last world with someone the server holds back.
  static constexpr double kMostHeld = 0.5;

  /// Leaves out figures the server held back. now is in seconds.
  void Add(const protocol::World& world, double now);

  protocol::World Shown(const protocol::World& newest, double now) const;

  /// In microseconds on the server's clock, or 0 before a world has come.
  int64_t Drawn(double now) const;

 private:
  struct Place {
    float x = 0.0f;
    float z = 0.0f;
  };
  struct Snapshot {
    /// In seconds on the server's clock.
    double sent = 0.0;
    /// How far our clock was ahead of the server's when it came.
    double ahead = 0.0;
    std::map<uint32_t, Position> players;
    std::map<uint32_t, Position> monsters;
  };
  double Then(double now) const;

  /// std::nullopt before its first. It goes on `most` seconds past its last.
  std::optional<Place> At(bool monster, uint32_t id, double then,
                          const std::deque<Snapshot>::const_iterator& after,
                          double most) const;

  std::deque<Snapshot> snapshots_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_INTERPOLATION_H_
