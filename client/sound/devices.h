#ifndef NANOMMO_CLIENT_SOUND_DEVICES_H_
#define NANOMMO_CLIENT_SOUND_DEVICES_H_

#include <cstdint>

#include "client/sound/synth.h"

namespace nanommo {

/// A portcullis on the way up, with a blow at `seconds` as it stops.
///
///   0..seconds  links of the chain, 6 a second, over iron that scrapes
///   seconds     a blow of iron on stone
Samples Portcullis(uint32_t seed, float seconds);

/// Coal that catches fire, about 1.5 seconds long.
Samples Ignition(uint32_t seed);

/// A bell of that height in meters, struck once. The pitch is 330 Hz at 1 m and
/// falls with the size. Modal synthesis with the partials of a church bell.
Samples Toll(uint32_t seed, float size);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_DEVICES_H_
