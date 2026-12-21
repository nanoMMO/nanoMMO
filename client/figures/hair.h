#ifndef NANOMMO_CLIENT_FIGURES_HAIR_H_
#define NANOMMO_CLIENT_FIGURES_HAIR_H_

#include <array>
#include <functional>
#include <vector>

#include <raylib.h>

#include "common/content/figures.pb.h"

namespace nanommo {

/// In head units from its middle, x to the figure's left, y up and z forward.
struct Grown {
  std::vector<Vector3> points;
  std::vector<Vector3> normals;
  std::vector<std::array<int, 3>> triangles;
  /// From 0 to 1, as a share of the hair's color.
  std::vector<float> shades;
};

/// body is the rest of the figure, as a distance that's negative inside.
Grown Grow(const figures::Locks& style,
           const std::function<float(Vector3)>& body);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_HAIR_H_
