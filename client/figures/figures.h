#ifndef NANOMMO_CLIENT_FIGURES_FIGURES_H_
#define NANOMMO_CLIENT_FIGURES_FIGURES_H_

#include <utility>
#include <vector>

#include <raylib.h>

#include "common/content/figures.pb.h"

namespace nanommo {

/// Puts the parts in place of the model's meshes, each bound to its bone alone
/// at the bind pose, which the clips then pose as they did the mesh. `metre` is
/// a metre in model units, and parts on missing bones are left out.
void Dress(Model& model, const std::vector<figures::Part>& parts, float metre,
           float blend = 0.0f);

/// The parts' mesh, bound to the model's bones the way Dress binds them, for
/// something that goes over the model's own, such as the hair.
Mesh Parts(const Model& model, const std::vector<figures::Part>& parts,
           float metre);

/// Hair grown from code (see hair.h) on the body's head, its biggest ball on
/// the "Head" bone, bound to that bone and kept out of the rest of the body.
Mesh GrowHair(const Model& model, const std::vector<figures::Part>& body,
              const figures::Locks& style, float metre);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_FIGURES_H_
