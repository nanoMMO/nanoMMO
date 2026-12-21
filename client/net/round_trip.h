#ifndef NANOMMO_CLIENT_NET_ROUND_TRIP_H_
#define NANOMMO_CLIENT_NET_ROUND_TRIP_H_

#include <cstdint>
#include <map>

namespace nanommo {

/// From sending a numbered input to the world that says it was applied.
class RoundTrip {
 public:
  /// now is in seconds.
  void Sent(uint32_t sequence, double now);

  /// The inputs up to acked were applied.
  void Acked(uint32_t acked, double now);

  /// Smoothed, or 0 at first.
  float milliseconds() const { return milliseconds_; }

 private:
  std::map<uint32_t, double> sent_;
  float milliseconds_ = 0.0f;
};

/// Returns how tall it is, for what goes under it.
float DrawRoundTrip(float milliseconds, float top, float right);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_ROUND_TRIP_H_
