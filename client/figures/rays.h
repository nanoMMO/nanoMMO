#ifndef NANOMMO_CLIENT_FIGURES_RAYS_H_
#define NANOMMO_CLIENT_FIGURES_RAYS_H_

#include "client/figures/arts.h"

namespace nanommo {

/// What a blow throws out from the place of the LIGHT art, once the light has
/// peaked and in the same color. The time that the light takes to go out says
/// how heavy the blow is.
///
/// ```
///      \    |||    /      pillar, from 0.45 s
///   `.   \  |||  /   .'
///  `-. `. \ ||| / .' .-'  rays over the ground, from 0.28 s
///  ~~~~~~~~~-*-~~~~~~~~~  ribbons on two slopes, from 0.33 s
/// ```
void DrawRays(const Moment& m, Canvas& canvas);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_RAYS_H_
