#ifndef NANOMMO_CLIENT_FIGURES_CRYSTALS_H_
#define NANOMMO_CLIENT_FIGURES_CRYSTALS_H_

#include <vector>

#include "client/render/triangles.h"
#include "common/content/items.pb.h"

namespace nanommo {

/// Mesh of a sword with `crystal` set, in the space of ForgeSword(). The core
/// line has the exact color Sword.edge, by which ForgeGlow() finds it.
std::vector<Face> GrowSword(const items::Sword& sword);

/// The same for the item picture, thicker and with less contrast between
/// facets, since print.frag inks a line where the color changes.
std::vector<Face> GrowSwordForPicture(const items::Sword& sword);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_CRYSTALS_H_
