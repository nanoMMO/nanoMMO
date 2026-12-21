#ifndef NANOMMO_COMMON_CONTENT_TREES_H_
#define NANOMMO_COMMON_CONTENT_TREES_H_

#include <string_view>

#include "absl/status/status.h"

#include "common/content/world.pb.h"

namespace nanommo {

/// With the defaults filled in, where colors of their own replace all of them.
world::Fir Filled(const world::Fir& fir);
world::Broadleaf Filled(const world::Broadleaf& broadleaf);
world::Decoration Filled(const world::Decoration& decoration);

/// A broad-leaved tree when it has no shape.
world::Tree Filled(const world::Tree& tree);
world::Wild Filled(const world::Wild& wild);

absl::Status CheckTrees(const world::World& world);

/// `what` names the building in errors.
absl::Status CheckDecorations(const world::Building& filled,
                              std::string_view what);

/// Fills in the named species and decorations, once CheckTrees has passed them.
void Named(const world::World& world, world::Land& land);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_TREES_H_
