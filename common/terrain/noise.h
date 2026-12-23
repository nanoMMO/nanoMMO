#ifndef NANOMMO_COMMON_TERRAIN_NOISE_H_
#define NANOMMO_COMMON_TERRAIN_NOISE_H_

#include <cstdint>

namespace nanommo {

/// Deterministic across machines.
uint32_t Hash(uint32_t seed, int32_t x, int32_t z);

/// Value noise in [-1, 1].
float Noise(uint32_t seed, float x, float z);

/// Fractal noise in [-1, 1]. Per octave, frequency doubles and amplitude
/// halves.
float Fractal(uint32_t seed, float x, float z, int octaves);

/// Sine of a fraction of a full turn. A Taylor series, since std::sin can
/// differ between machines.
float SineOfTurn(float turn);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_NOISE_H_
