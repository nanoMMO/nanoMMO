#ifndef NANOMMO_CLIENT_FIGURES_THUNDER_H_
#define NANOMMO_CLIENT_FIGURES_THUNDER_H_

#include "client/figures/arts.h"

namespace nanommo {

/// Arcs that crawl along the blade and jump to it from around the caster, or
/// all over a target.
void DrawArcs(const Moment& m, Canvas& canvas);
/// One jagged bolt out of the sky, with branches, that strikes three times.
void DrawThunder(const Moment& m, Canvas& canvas);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_THUNDER_H_
