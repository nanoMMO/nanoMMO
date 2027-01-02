#ifndef NANOMMO_CLIENT_FIGURES_SCROLL_MODELS_H_
#define NANOMMO_CLIENT_FIGURES_SCROLL_MODELS_H_

#include <vector>

#include "client/render/triangles.h"

namespace nanommo {

/// Meters from the foot of a scroll to the top, open or rolled up.
inline constexpr float kScrollTall = 0.72f;

/// Meters from the foot of a rolled up scroll to the axis of the roll.
inline constexpr float kRolledMiddle = 0.36f;

/// Half the length of the paper of a rolled up scroll. Meters.
inline constexpr float kRolledHalf = 0.455f;

/// One roll of parchment on a gilt rod, with two gilt bands, and a red ribbon
/// that a wax seal holds in front and behind. It lies level along x, and faces
/// z.
///
/// ```
///           _____                     _____
///          |  |  |---.___     ___.---|  |  |
///   <>=<>==|  |  |       | ,-. |      |  |  |==<>=<>    from the end:
///          |  |  |___.---| `-' |---.__|  |  |           the sheet winds 2.6
///          |__|__|~~~~~  |/ \|   ~~~~~|__|__|           times around the rod,
///           band  lip    /   \       band  end          and the lip is loose
///                       ribbon
/// ```
std::vector<Face> ClosedScroll();

/// Unrolled between two rods, with a '?' on both sides. From the end, one sheet
/// goes through both rolls.
///
/// ```
///     .-.
///    | @ |      front is to the right, and the sheet hangs behind the rolls
///    |'-'
///    |
///     \
///    |.-.
///    | @ |
///     '-'
/// ```
std::vector<Face> OpenScroll();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SCROLL_MODELS_H_
