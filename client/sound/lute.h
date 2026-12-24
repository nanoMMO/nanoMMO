#ifndef NANOMMO_CLIENT_SOUND_LUTE_H_
#define NANOMMO_CLIENT_SOUND_LUTE_H_

#include <atomic>
#include <span>

#include "client/sound/synth.h"
#include "client/sound/tune.h"

namespace nanommo {

/// Loop of a lute in a courtyard, as long as the tune. The same tune gives the
/// same samples. Returns early without samples once `stop` is true.
///
/// ```
///  tune --> plucks --> string: +--> delay of a period --> low pass --+--> body
///                              |                                     |     |
///                              +-------------- loss <----------------+     v
///                                                          loop <------- echo
/// ```
Samples LuteSound(std::span<const LuteBar> tune, const std::atomic<bool>& stop);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_LUTE_H_
