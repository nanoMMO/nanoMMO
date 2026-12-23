#ifndef NANOMMO_TOOLS_CHEAT_MEASURE_H_
#define NANOMMO_TOOLS_CHEAT_MEASURE_H_

#include <cstdint>
#include <deque>

namespace nanommo {

/// Speed of a player on the server, measured from snapshots.
class Speedometer {
 public:
  /// sent is in seconds of server time. Older snapshots are ignored.
  void Add(double sent, float x, float z);

  /// Path length over the last second. 0 before two snapshots.
  float MetresASecond() const;

 private:
  struct Place {
    double sent = 0.0;
    float x = 0.0f;
    float z = 0.0f;
  };
  std::deque<Place> places_;
};

/// Rate of a player's hits, from EVENT_HIT.
class Hits {
 public:
  /// at is in seconds of local time.
  void Add(double at, uint32_t amount);

  /// Mean over the last 5 s.
  float PerSecond(double now) const;
  float DamagePerSecond(double now) const;

 private:
  struct Hit {
    double at = 0.0;
    uint32_t amount = 0;
  };
  std::deque<Hit> hits_;
};

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_CHEAT_MEASURE_H_
