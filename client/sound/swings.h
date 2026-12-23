#ifndef NANOMMO_CLIENT_SOUND_SWINGS_H_
#define NANOMMO_CLIENT_SOUND_SWINGS_H_

#include <cstdint>

#include "client/sound/impacts.h"
#include "client/sound/synth.h"

namespace nanommo {

/// Seconds from the first sample to the maximum speed.
constexpr float kSwingPeak = 0.11f;

/// Seconds from the maximum speed to the contact. The gap keeps the onset of
/// the impact unmasked.
constexpr float kSwingLead = 0.022f;

/// Aerodynamic noise of a swing with its follow-through.
Samples Swing(Arm arm, uint32_t seed);

/// Broadband noise of a body that dashes past, loudest after kRushPeak seconds.
constexpr float kRushPeak = 0.06f;
Samples RushOfAir(uint32_t seed);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_SWINGS_H_
