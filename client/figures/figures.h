#ifndef NANOMMO_CLIENT_FIGURES_FIGURES_H_
#define NANOMMO_CLIENT_FIGURES_FIGURES_H_

#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/head.h"
#include "client/figures/skin.h"
#include "common/content/figures.h"
#include "common/content/figures.pb.h"
#include "common/content/monsters.pb.h"

namespace nanommo {

/// Replaces the model's meshes. `metre` is a meter in model units. `half` is
/// multiplied into the left half of the face.
void Dress(Model& model, const std::vector<figures::Part>& parts, float metre,
           float blend = 0.0f, const HeadShape& head = {},
           std::optional<Color> half = std::nullopt);

/// An animal's body with the trunk `girth` times as wide, and the neck and
/// thighs less so. The belly hangs, which keeps the back at the same height.
monsters::Body Fattened(monsters::Body body, float girth);

/// The parts' mesh, for what goes over that of the model.
Mesh Parts(const Model& model, const std::vector<figures::Part>& parts,
           float metre, const HeadShape& head = {});

/// A mesh of corners in the bind pose, three a triangle.
Mesh Sewn(std::span<const SkinCorner> corners, bool boned = true);

/// The parts as they come off at a bone, without bones. `scale` makes model
/// units meters, which the mesh is in from the bone's joint.
Mesh Loosened(const Model& model, const std::vector<figures::Part>& parts,
              float metre, int bone, float scale);

/// Grown on HeadBallOf() the body (see hair.h). `most` is how far the hair
/// stands off the ball, in radii. 0 for as it grows. `way` is Lit()'s.
Mesh GrowHair(const Model& model, const std::vector<figures::Part>& body,
              const figures::Locks& style, float metre,
              const HeadShape& head = {}, float most = 0.0f, uint32_t way = 0);

/// The mouth and both eyes with their lines, just off HeadBallOf() the body. An
/// empty mesh for a pick without them.
Mesh DrawFace(const Model& model, const std::vector<figures::Part>& body,
              const figures::Figures& figures, const FacePick& pick,
              float metre, const HeadShape& head = {});

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_FIGURES_H_
