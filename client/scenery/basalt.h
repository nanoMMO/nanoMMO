#ifndef NANOMMO_CLIENT_SCENERY_BASALT_H_
#define NANOMMO_CLIENT_SCENERY_BASALT_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"

namespace nanommo {

/// Six-sided columns that stand close together, in meters.
struct Stack {
  float x = 0.0f;
  float z = 0.0f;
  float radius = 4.0f;
  /// Of the tallest, in the middle of the stack.
  float height = 6.0f;
  /// How soon they get lower on the way out, from 0 for a flat top.
  float falls = 1.0f;
  /// How far their tops are from level with each other.
  float rough = 0.5f;
};

/// From 3 m under y = 0, which hides their feet.
std::vector<Face> BasaltColumns(const std::vector<Stack>& stacks, Color sides,
                                Color tops, uint32_t seed);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_BASALT_H_
