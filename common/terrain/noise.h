#ifndef NANOMMO_COMMON_TERRAIN_NOISE_H_
#define NANOMMO_COMMON_TERRAIN_NOISE_H_

#include <cstdint>

namespace nanommo {

/// The same for a seed and a point on all machines.
uint32_t Hash(uint32_t seed, int32_t x, int32_t z);

/// Value noise, from -1 to 1.
float Noise(uint32_t seed, float x, float z);

/// Octaves of noise, each twice as fine and half as strong, from -1 to 1.
float Fractal(uint32_t seed, float x, float z, int octaves);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_NOISE_H_
