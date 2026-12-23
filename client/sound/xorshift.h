#ifndef NANOMMO_CLIENT_SOUND_XORSHIFT_H_
#define NANOMMO_CLIENT_SOUND_XORSHIFT_H_

#include <cstdint>

namespace nanommo {

/// Marsaglia's xorshift32. The seeds of the violin, one of which gives the
/// modes of its body, were chosen with these numbers and not with those of
/// Noise.
class Xorshift {
 public:
  explicit Xorshift(uint32_t seed) : state_(seed * 2654435761u + 12345u) {
    for (int i = 0; i < 4; ++i) {
      Uniform();
    }
  }

  /// In [0, 1).
  float Uniform() {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return static_cast<float>(state_ >> 8) * (1.0f / 16777216.0f);
  }

  float Between(float low, float high) {
    return low + (high - low) * Uniform();
  }

  /// White noise, in [-1, 1).
  float Next() { return Between(-1.0f, 1.0f); }

 private:
  uint32_t state_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_XORSHIFT_H_
