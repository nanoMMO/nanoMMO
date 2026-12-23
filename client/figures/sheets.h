#ifndef NANOMMO_CLIENT_FIGURES_SHEETS_H_
#define NANOMMO_CLIENT_FIGURES_SHEETS_H_

#include <vector>

#include <raylib.h>

#include "client/figures/skin.h"
#include "common/content/figures.pb.h"

namespace nanommo {

/// Alpha of a sheet with a sheer of just over 0, and of 1. world.frag reads
/// the share between them.
inline constexpr float kLeastSheer = 192.0f;
inline constexpr float kMostSheer = 247.0f;

/// Triangles of both sides of a SHAPE_SHEET part in the bind pose, three
/// corners each. `metre` is a meter in model units. Empty if the model lacks
/// the bone.
std::vector<SkinCorner> Folded(const Model& model, const figures::Part& part,
                               float metre);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SHEETS_H_
