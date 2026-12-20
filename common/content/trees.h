#ifndef NANOMMO_COMMON_CONTENT_TREES_H_
#define NANOMMO_COMMON_CONTENT_TREES_H_

#include <string_view>

#include "absl/status/status.h"

#include "common/content/world.pb.h"

namespace nanommo {

/// The shapes and the decoration with the defaults in each part they leave
/// out, which are the first fir's, broad-leaved tree's and decoration's of
/// its kind. Colours of their own take the place of the defaults' colours.
world::Fir Filled(const world::Fir& fir);
world::Broadleaf Filled(const world::Broadleaf& broadleaf);
world::Decoration Filled(const world::Decoration& decoration);

/// The tree's and the wild one's shape with the defaults filled in, a
/// broad-leaved tree's for none.
world::Tree Filled(const world::Tree& tree);
world::Wild Filled(const world::Wild& wild);

/// What's wrong with the world's species and decorations, such as two of one
/// name, one of no shape or kind, a size of 0 or a count its kind can't
/// draw, and with the names the lands' trees, wild ones and buildings'
/// decorations go by, such as a name that isn't in the file, or a shape of
/// their own that isn't their species' or a kind that isn't their
/// decoration's.
absl::Status CheckTrees(const world::World& world);

/// What's wrong with the decorations a building wears, with the defaults
/// filled in, such as lights or baubles on something other than a fir, two
/// of one kind, or a count its kind can't draw. `what` names the building.
absl::Status CheckDecorations(const world::Building& filled,
                              std::string_view what);

/// The land, whose trees, wild ones and buildings' decorations go by the
/// names the world file gives, with each one's shape or kind the named
/// one's, and the parts it gives of its own in their place. The world has to
/// be one whose names CheckTrees passed.
void Named(const world::World& world, world::Land& land);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_TREES_H_
