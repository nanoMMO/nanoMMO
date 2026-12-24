#ifndef NANOMMO_CLIENT_FIGURES_EMBLEMS_H_
#define NANOMMO_CLIENT_FIGURES_EMBLEMS_H_

#include <functional>

#include <raylib.h>

#include "common/content/factions.pb.h"

namespace nanommo {

/// Calls `fill` with the convex quads of an emblem, which reach about 1 from
/// the origin, with y up.
void TraceEmblem(
    factions::Emblem emblem,
    const std::function<void(Vector2, Vector2, Vector2, Vector2)>& fill);

/// Dark on a light cloth and pale on a dark one.
Color EmblemInk(Color cloth);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_EMBLEMS_H_
