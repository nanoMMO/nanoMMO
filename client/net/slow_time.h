#ifndef NANOMMO_CLIENT_NET_SLOW_TIME_H_
#define NANOMMO_CLIENT_NET_SLOW_TIME_H_

#include <deque>
#include <vector>

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Slow motion on the client of a player who dies, while the server runs on.
/// Snapshots and events wait until the drawn time reaches them, and the client
/// then catches up.
///
/// ```
///   speed   1.5                     .---------.
///           1    ---.              /           `------- behind() is 0
///           0.65    |          .--'
///           0.25    `--------'
///                   death      kLasts
///
///   arrives      s1   s2   s3   s4   s5   s6
///   drawn        s1        s2         s3   s4 s5 s6
/// ```
class SlowTime {
 public:
  /// Seconds of slow motion, and the speeds at the start and at the end.
  static constexpr float kLasts = 3.0f;
  static constexpr float kSlowest = 0.25f;
  static constexpr float kEases = 0.65f;
  static constexpr float kCatchesUp = 1.5f;

  /// Seconds that the drawn world moves on by in a frame of `seconds`.
  float Advance(float seconds);

  /// Seconds between the drawn world and the newest one.
  double behind() const { return behind_; }

  /// Starts as the client's player dies, and goes to the newest snapshot at
  /// once as they come back. `now` is local time in seconds, as for Due().
  void Follow(const protocol::World& newest, double now);

  /// The snapshot to draw, `newest` at full speed.
  const protocol::World& Shown(const protocol::World& newest) const;
  const protocol::World& Shown(protocol::World&& newest) const = delete;

  /// Takes the events that have arrived, and returns those to show now.
  std::vector<protocol::Event> Due(std::vector<protocol::Event> arrived,
                                   double now);

 private:
  template <typename T>
  struct Waiting {
    double at = 0.0;
    T what;
  };

  void Start();

  /// The client's player was alive in the last snapshot.
  bool alive_ = false;
  bool slows_ = false;
  /// Seconds since the death.
  float since_ = 0.0f;
  float speed_ = 1.0f;
  double behind_ = 0.0;
  /// The first is the one to draw.
  std::deque<Waiting<protocol::World>> worlds_;
  std::deque<Waiting<protocol::Event>> events_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_SLOW_TIME_H_
