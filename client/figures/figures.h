#ifndef NANOMMO_CLIENT_FIGURES_FIGURES_H_
#define NANOMMO_CLIENT_FIGURES_FIGURES_H_

#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/head.h"
#include "common/content/figures.pb.h"

namespace nanommo {

/// Replaces the model's meshes. `metre` is a meter in model units.
void Dress(Model& model, const std::vector<figures::Part>& parts, float metre,
           float blend = 0.0f, const HeadShape& head = {});

/// The parts' mesh, for what goes over the model's own.
Mesh Parts(const Model& model, const std::vector<figures::Part>& parts,
           float metre, const HeadShape& head = {});

/// The parts as they come off at a bone, without bones. `scale` makes model
/// units meters, which the mesh is in from the bone's joint.
Mesh Loosened(const Model& model, const std::vector<figures::Part>& parts,
              float metre, int bone, float scale);

/// Grown on HeadBallOf() the body (see hair.h). `most` is how far the hair
/// stands off the ball, in radii. 0 for as it grows.
Mesh GrowHair(const Model& model, const std::vector<figures::Part>& body,
              const figures::Locks& style, float metre,
              const HeadShape& head = {}, float most = 0.0f);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_FIGURES_H_
