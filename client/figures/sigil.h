#ifndef NANOMMO_CLIENT_FIGURES_SIGIL_H_
#define NANOMMO_CLIENT_FIGURES_SIGIL_H_

#include "client/figures/arts.h"

namespace nanommo {

/// A magic circle on the ground, drawn over for_ms with an edge of the star
/// for each blow. The inner part rises and fades over stay_ms.
void DrawSigil(const Moment& m, Canvas& canvas);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SIGIL_H_
