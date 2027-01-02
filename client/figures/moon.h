#ifndef NANOMMO_CLIENT_FIGURES_MOON_H_
#define NANOMMO_CLIENT_FIGURES_MOON_H_

#include "client/figures/arts.h"

namespace nanommo {

/// A moon with seas and craters that rises over for_ms and is cut in two. The
/// halves fall to the ground, where they break up.
void DrawMoon(const Moment& m, Canvas& canvas);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_MOON_H_
