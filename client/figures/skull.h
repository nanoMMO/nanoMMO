#ifndef NANOMMO_CLIENT_FIGURES_SKULL_H_
#define NANOMMO_CLIENT_FIGURES_SKULL_H_

#include <vector>

#include <raylib.h>

#include "client/figures/skin.h"
#include "common/content/figures.pb.h"

namespace nanommo {

/// Triangles of a SHAPE_SKULL part in the bind pose, three corners each.
///
/// ```
///      .-"""-.        cranium, 2 wide by definition
///     /       \
///    |  _   _  |      brow, over sockets cut into the bone
///    | (_) (_) |
///     \_  ^  _/       cheekbones, and the hole of the nose
///      |HHHHH|        two rows of teeth
///      \HHHHH/
///       '---'         jaw, apart from the rest
/// ```
///
/// Worked out once and scaled by the size of the part, which is the half width
/// of the cranium by axis.
std::vector<SkinCorner> Skull(const Model& model, const figures::Part& part,
                              float metre);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SKULL_H_
