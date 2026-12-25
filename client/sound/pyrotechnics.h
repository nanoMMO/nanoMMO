#ifndef NANOMMO_CLIENT_SOUND_PYROTECHNICS_H_
#define NANOMMO_CLIENT_SOUND_PYROTECHNICS_H_

#include <cstdint>

#include "client/sound/synth.h"

namespace nanommo {

/// A shell out of its mortar, a thump and a whistle that climbs with it.
Samples Liftoff(uint32_t seed);

/// A burst in the open, about 4 seconds long. A crack, a boom round 180 Hz,
/// its echoes off the land, a rolling tail and the hiss of the stars.
Samples ShellBurst(uint32_t seed);

/// Sparkles that go off one by one.
Samples Sparkles(uint32_t seed);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_PYROTECHNICS_H_
