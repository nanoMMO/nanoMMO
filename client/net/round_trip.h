#ifndef NANOMMO_CLIENT_NET_ROUND_TRIP_H_
#define NANOMMO_CLIENT_NET_ROUND_TRIP_H_

#include <cstdint>
#include <map>

namespace nanommo {

/// Round-trip time from sending an input to the snapshot that acks it.
class RoundTrip {
 public:
  /// Seconds.
  void Sent(uint32_t sequence, double now);

  /// acked is World.acked, the last sequence the server applied.
  void Acked(uint32_t acked, double now);

  /// Exponential moving average. 0 before the first ack.
  float milliseconds() const { return milliseconds_; }

 private:
  std::map<uint32_t, double> sent_;
  float milliseconds_ = 0.0f;
};

/// Draws the RTT as text and returns its height in pixels.
float DrawRoundTrip(float milliseconds, float top, float right);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_ROUND_TRIP_H_
