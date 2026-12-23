#ifndef NANOMMO_COMMON_CONTENT_TREES_H_
#define NANOMMO_COMMON_CONTENT_TREES_H_

#include <string_view>

#include "absl/status/status.h"

#include "common/content/world.pb.h"

namespace nanommo {

/// Fills in the defaults. Given colors replace the default list.
world::Fir Filled(const world::Fir& fir);
world::Broadleaf Filled(const world::Broadleaf& broadleaf);
world::Decoration Filled(const world::Decoration& decoration);

/// A tree without a shape becomes a broadleaf.
world::Tree Filled(const world::Tree& tree);
world::Wild Filled(const world::Wild& wild);

absl::Status CheckTrees(const world::World& world);

/// `what` names the building in error messages.
absl::Status CheckDecorations(const world::Building& filled,
                              std::string_view what);

/// Resolves the names of species and decorations. Requires CheckTrees().
void Named(const world::World& world, world::Land& land);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_TREES_H_
