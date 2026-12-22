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
  /// Of the tallest, in its middle.
  float height = 6.0f;
  /// How soon they get lower on the way out, from 0 for a flat top.
  float falls = 1.0f;
  /// How far their tops are from level with each other.
  float rough = 0.5f;
};

/// From under the lava, which hides their feet.
std::vector<Face> BasaltColumns(const std::vector<Stack>& stacks, Color sides,
                                Color tops, uint32_t seed);

/// In meters, with its foot under y = 0.
struct Volcano {
  float x = 0.0f;
  float z = 0.0f;
  float radius = 100.0f;
  float height = 80.0f;
  float crater = 12.0f;
  uint32_t seed = 1;

  /// Of the slope that far from its middle, on a way round it in radians.
  float Height(float turn, float out) const;
};

std::vector<Face> VolcanoSlopes(const Volcano& volcano, Color rock, Color ash);

/// A corner of a run of lava down the slope.
struct RunCorner {
  Vector3 at;
  /// From -1 to 1 across it, and in meters down from the crater.
  float across;
  float down;
  /// From 1 at the crater to 0 where it ends.
  float heat;
};

/// Triangles, three corners each.
std::vector<RunCorner> LavaRuns(const Volcano& volcano, int runs);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_BASALT_H_
