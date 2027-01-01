#ifndef NANOMMO_CLIENT_NET_INTERPOLATION_H_
#define NANOMMO_CLIENT_NET_INTERPOLATION_H_

#include <cstdint>
#include <deque>
#include <map>
#include <optional>

#include "client/net/strolls.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"
#include "common/terrain/ground.h"

namespace nanommo {

/// Snapshot interpolation of the other players and the monsters. Draws them in
/// the past, between the two buffered snapshots around the drawn time.
///
/// ```
///  World --Add()--> snapshots_, the last 20
///
///      s17       s18         s19       s20
///   ----+---------+-----^-----+---------+----^---> World.sent, server clock
///                       |                    |
///               now - Behind(now)     now - LeastAhead()
///                       |<---- Delay() ---->|      60 to 150 ms
///
///  Shown()  s18 and s19 around the drawn time, position = Mix(s18, s19)
///           no snapshot after it, extrapolated up to kMostAhead
/// ```
///
/// Wanted() adapts the delay to the jitter of the last 80 arrivals. The drawn
/// time slews toward it by 5% at most.
class Interpolation {
 public:
  /// Seconds. kDelay is for the first 20 snapshots, then Wanted() sets it.
  static constexpr double kDelay = 0.1;
  static constexpr double kLeastDelay = 0.06;
  static constexpr double kMostDelay = 0.15;
  /// Margin on top of Wait().
  static constexpr double kSpare = 0.004;

  /// Seconds of extrapolation past the newest snapshot.
  static constexpr double kMostAhead = 0.1;

  /// The same for held units, which can miss several snapshots.
  static constexpr double kMostHeld = 0.5;

  /// Skips units in held_players and held_monsters, whose positions are stale.
  /// now is local time in seconds.
  void Add(const protocol::World& world, double now);

  /// With the ground, a jump keeps its curve while the land rises or falls away
  /// under it.
  protocol::World Shown(const protocol::World& newest, double now,
                        const WorldGround* ground = nullptr);

  /// Drawn time on the server clock, in microseconds. 0 before a snapshot.
  int64_t Drawn(double now) const;

  /// Local clock minus the drawn time, in seconds. Includes the clock offset.
  double Behind(double now) const;

  /// Delay in seconds without the clock offset. 0 before the first snapshot.
  double Delay(double now) const;

  /// The third longest time that one of the last 80 snapshots had to last, in
  /// seconds, which the delay is made from. nullopt in the first second.
  std::optional<double> Wait() const;

 private:
  struct Place {
    float x = 0.0f;
    float z = 0.0f;
    float height = 0.0f;
    int storey = 0;
    /// `height` is the level of the soles above the sea, for one in the air.
    bool aloft = false;
    /// Extrapolated past the last snapshot with the unit.
    bool guessed = false;
    /// From a single snapshot, without a velocity.
    bool alone = false;
    /// Send time of the later snapshot, in seconds on the server clock.
    double sent = 0.0;
  };
  /// Drawn state in the previous frame, for blending out extrapolation errors.
  struct Last {
    Place place;
    double at = 0.0;
    /// m/s.
    float speed_x = 0.0f;
    float speed_z = 0.0f;
    float speed_height = 0.0f;
    /// Remaining error in meters, added to the interpolated position.
    float off_x = 0.0f;
    float off_z = 0.0f;
    float off_height = 0.0f;
  };
  /// Seconds.
  struct Arrival {
    /// Send interval since the previous snapshot.
    double gap = 0.0;
    /// Arrival on the local clock minus the send time on the server clock.
    double ahead = 0.0;
  };
  struct Snapshot {
    /// Seconds on the server clock.
    double sent = 0.0;
    std::map<uint32_t, Position> players;
    std::map<uint32_t, Position> monsters;
  };
  double Then(double now) const { return now - Behind(now); }
  /// Smallest Arrival::ahead, the clock offset plus the minimum latency.
  double LeastAhead() const;
  /// Target for Behind().
  double Wanted() const;

  /// Extrapolates up to `most` seconds. nullopt if no snapshot has the unit.
  std::optional<Place> At(bool monster, uint32_t id, double then,
                          const std::deque<Snapshot>::const_iterator& after,
                          double most, const WorldGround* ground) const;

  Place Eased(Last& last, Place place, double now) const;
  /// nullopt draws the unit at its position in the newest snapshot.
  std::optional<Place> Draw(std::map<uint32_t, Last>& units, uint32_t id,
                            const std::optional<Place>& place, double now);

  std::deque<Snapshot> snapshots_;
  std::deque<Arrival> arrivals_;
  double wanted_ = 0.0;
  /// Behind() at since_, the local arrival time of the newest snapshot.
  double behind_ = 0.0;
  double since_ = 0.0;
  std::map<uint32_t, Last> players_;
  std::map<uint32_t, Last> monsters_;
  Strolls strolls_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_INTERPOLATION_H_
