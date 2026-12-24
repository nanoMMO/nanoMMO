#ifndef NANOMMO_CLIENT_FIGURES_EMBLEMS_H_
#define NANOMMO_CLIENT_FIGURES_EMBLEMS_H_

#include <array>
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

/// Shares of the drop of a faction's flag.
inline constexpr float kFlagHalf = 1.0f / 2.8f;
inline constexpr float kFlagNotch = 0.18f;

enum class Thread { kCloth, kHem, kEmblem };

/// The flag of a faction, the same in the HUD, in the lobby, in a town and on
/// the field. Calls `fill` with convex quads, x from -1 to 1 across and y from
/// 0 at the bar to 1 at the tips. The cloth has `across` columns, which has to
/// be even, and `down` rows over the hem.
///
/// ```
///   o==============o   bar
///   |    emblem    |
///   |     ____     |
///   |  .-' __ '-.  |   hem
///   |-' .-'  '-. '-|
///   |.-'        '-.|   tips, kFlagNotch below the middle
/// ```
void TraceFlag(factions::Emblem emblem, int across, int down,
               const std::function<void(const std::array<Vector2, 4>& quad,
                                        Thread thread)>& fill);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_EMBLEMS_H_
