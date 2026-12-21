#ifndef NANOMMO_CLIENT_FIGURES_FIGURES_H_
#define NANOMMO_CLIENT_FIGURES_FIGURES_H_

#include <utility>
#include <vector>

#include <raylib.h>

#include "common/content/figures.pb.h"

namespace nanommo {

/// Replaces the model's meshes. `metre` is a meter in model units.
void Dress(Model& model, const std::vector<figures::Part>& parts, float metre,
           float blend = 0.0f);

/// The parts' mesh, for what goes over the model's own.
Mesh Parts(const Model& model, const std::vector<figures::Part>& parts,
           float metre);

/// On the biggest ball of the "Head" bone (see hair.h).
Mesh GrowHair(const Model& model, const std::vector<figures::Part>& body,
              const figures::Locks& style, float metre);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_FIGURES_H_
