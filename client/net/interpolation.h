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
  /// In seconds, two of the server's ticks, until it knows how evenly worlds
  /// come, and then between these.
  static constexpr double kDelay = 0.1;
  static constexpr double kLeastDelay = 0.06;
  static constexpr double kMostDelay = 0.15;

  /// In seconds past the newest world.
  static constexpr double kMostAhead = 0.1;

  /// In seconds past the last world with someone the server holds back.
  static constexpr double kMostHeld = 0.5;

  /// Leaves out figures the server held back. now is in seconds.
  void Add(const protocol::World& world, double now);

  protocol::World Shown(const protocol::World& newest, double now);

  /// In microseconds on the server's clock, or 0 before a world has come.
  int64_t Drawn(double now) const;

  /// In seconds, how far it draws behind our clock, which goes to what's wanted
  /// too slowly to see in how they walk.
  double Behind(double now) const;

  /// In seconds, how far it draws behind the worlds that take least to come, or
  /// 0 before one has come.
  double Delay(double now) const;

 private:
  struct Place {
    float x = 0.0f;
    float z = 0.0f;
    int storey = 0;
    /// Past its last world, where it would be if it had gone on.
    bool guessed = false;
    /// From a single world, which doesn't say where it's going.
    bool alone = false;
    /// When the later of the worlds it's from was sent.
    double sent = 0.0;
  };
  /// Where one was drawn last, to close on its true place from a wrong guess.
  struct Last {
    Place place;
    double at = 0.0;
    /// In m/s.
    float speed_x = 0.0f;
    float speed_z = 0.0f;
    /// In meters from its true place.
    float off_x = 0.0f;
    float off_z = 0.0f;
  };
  /// In seconds.
  struct Arrival {
    /// Since the world before it was sent.
    double gap = 0.0;
    /// How far our clock was ahead of the server's when it came.
    double ahead = 0.0;
  };
  struct Snapshot {
    /// In seconds on the server's clock.
    double sent = 0.0;
    std::map<uint32_t, Position> players;
    std::map<uint32_t, Position> monsters;
  };
  double Then(double now) const { return now - Behind(now); }
  /// How far our clock was ahead for the world that took least to come.
  double LeastAhead() const;
  /// How far to draw behind our clock for a world to have come by then.
  double Wanted() const;

  /// std::nullopt before its first. It goes on `most` seconds past its last.
  std::optional<Place> At(bool monster, uint32_t id, double then,
                          const std::deque<Snapshot>::const_iterator& after,
                          double most) const;

  Place Eased(Last& last, Place place, double now) const;
  /// Where to draw it, or std::nullopt for where its newest world has it.
  std::optional<Place> Draw(std::map<uint32_t, Last>& units, uint32_t id,
                            const std::optional<Place>& place, double now);

  std::deque<Snapshot> snapshots_;
  std::deque<Arrival> arrivals_;
  double wanted_ = 0.0;
  /// As it was when the newest world came, by our clock.
  double behind_ = 0.0;
  double since_ = 0.0;
  std::map<uint32_t, Last> players_;
  std::map<uint32_t, Last> monsters_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_INTERPOLATION_H_
