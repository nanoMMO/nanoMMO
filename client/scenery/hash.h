#ifndef NANOMMO_CLIENT_SCENERY_HASH_H_
#define NANOMMO_CLIENT_SCENERY_HASH_H_

#include <cstdint>

namespace nanommo {

/// Scrambles the bits of a number, for dice that are the same in each frame.
/// sea.frag and fall.glsl have the same.
constexpr uint32_t Hash(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return x;
}

constexpr uint32_t Hash(uint32_t a, uint32_t b) {
  return Hash(a ^ Hash(b + 0x9E3779B9u));
}

/// The upper 24 bits of a hash as a number from 0 to 1.
constexpr float Unit(uint32_t hash) {
  return static_cast<float>(hash >> 8) * (1.0f / 16777216.0f);
}

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_HASH_H_
