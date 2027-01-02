#ifndef NANOMMO_CLIENT_SOUND_COLLAPSE_H_
#define NANOMMO_CLIENT_SOUND_COLLAPSE_H_

#include <cstdint>

#include "client/sound/synth.h"

namespace nanommo {

/// A stone tower that falls over, about 4 seconds long. `lands` is the time at
/// which the top hits the ground, in seconds.
///
///   0          gives way, a Quake at 0.4
///   0..lands   noise in five bands that swells, with 7 stones ever closer
///   lands      a Quake
///   lands..    9 stones ever farther apart, grains and a low roll
Samples Collapse(uint32_t seed, float lands);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_COLLAPSE_H_
