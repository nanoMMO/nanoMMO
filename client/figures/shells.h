#ifndef NANOMMO_CLIENT_FIGURES_SHELLS_H_
#define NANOMMO_CLIENT_FIGURES_SHELLS_H_

#include <vector>

#include <raylib.h>

#include "client/figures/skin.h"
#include "common/content/figures.pb.h"

namespace nanommo {

/// Triangles of a SHAPE_SHELL part in the bind pose, three corners each, with
/// smooth normals. `metre` is a meter in model units. Empty if the model lacks
/// one of the part's joints.
std::vector<SkinCorner> Shell(const Model& model, const figures::Part& part,
                              float metre);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SHELLS_H_
