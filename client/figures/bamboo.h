#ifndef NANOMMO_CLIENT_FIGURES_BAMBOO_H_
#define NANOMMO_CLIENT_FIGURES_BAMBOO_H_

#include "client/figures/arts.h"

namespace nanommo {

/// A stalk under each spot that's off the ground, and Fx.count more around the
/// target.
///
/// ```
///   grows, before the spot    sways, once left     cut, over stay_ms
///         o                        )                    __--
///         |                       (                    /
///   ______|______          ________)_____         ____|_______
/// ```
void DrawBamboo(const Moment& m, Canvas& canvas);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_BAMBOO_H_
