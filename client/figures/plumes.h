#ifndef NANOMMO_CLIENT_FIGURES_PLUMES_H_
#define NANOMMO_CLIENT_FIGURES_PLUMES_H_

#include <vector>

#include <raylib.h>

#include "client/figures/skin.h"
#include "common/content/figures.pb.h"

namespace nanommo {

/// Triangles of the feathers of a SHAPE_PLUMES part in the bind pose, three
/// corners each. `metre` is a meter in model units. Empty if the model lacks
/// one of the bones.
std::vector<SkinCorner> Feathered(const Model& model, const figures::Part& part,
                                  float metre);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_PLUMES_H_
