#ifndef NANOMMO_COMMON_TERRAIN_GROVES_H_
#define NANOMMO_COMMON_TERRAIN_GROVES_H_

#include <cstdint>
#include <span>
#include <vector>

#include "common/terrain/place.h"

namespace nanommo {

struct Size {
  float smallest = 0.0f;
  float spread = 0.0f;
};

/// See Trees in common/content/world.proto.
struct TreeSizes {
  float tall = 0.0f;
  float giants = 0.0f;
  Size size;
  Size tall_size;
  Size giant_size;
  float lowest = 1.0f;
  float highest = 11.0f;
  /// Of the usual number of trees.
  float share = 1.0f;
};

/// Index picked in proportion to the weights by a roll in [0, 1), or -1 without
/// weights.
int PickWild(const std::vector<uint32_t>& weights, float roll);

/// Roll for PickWild() that the trees of a stand share, in [0, 1]. A stand is
/// about 26 m across, and the rolls of stands side by side are far apart.
float StandRoll(uint32_t seed, LocalPlace at);

/// Trees on the way from one land to another. See
/// Continent.Stretch in common/content/world.proto.
struct Grove {
  /// 0 in the northern land and 1 in the southern one.
  float at = 0.0f;
  TreeSizes trees;
  /// Weights and heights of the species, as in IslandShape.
  std::vector<uint32_t> wild;
  std::vector<float> wild_heights;
};

/// Trees of a place between two groves.
struct GroveMix {
  /// Sum of TreeSizes::share of both by how close they are.
  float share = 0.0f;
  /// Part of the place's trees that the next grove has, in [0, 1].
  float next = 0.0f;
  /// Index of the grove north of the place.
  int north = 0;
};

/// `groves` are in the order of Grove::at, with one at 0 and one at 1.
GroveMix MixAt(std::span<const Grove> groves, float at);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_GROVES_H_
