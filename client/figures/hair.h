#ifndef NANOMMO_CLIENT_FIGURES_HAIR_H_
#define NANOMMO_CLIENT_FIGURES_HAIR_H_

#include <raylib.h>

#include <array>
#include <functional>
#include <vector>

#include "common/content/figures.pb.h"

namespace nanommo {

/// Hair grown from code, in the head's own units, with its middle at 0 and
/// its radius 1, x to the figure's left, y up and z forward.
struct Grown {
  std::vector<Vector3> points;
  /// Out of the hair at each point, smooth, which says which side of each
  /// triangle is outside.
  std::vector<Vector3> normals;
  std::vector<std::array<int, 3>> triangles;
  /// How light each triangle is, from 0 to 1, as a share of the hair's
  /// colour, darker in among the locks and along the seams between them.
  std::vector<float> shades;
};

/// The style's cap, locks, tail and beard as triangles, the locks kept out
/// of the rest of the figure, which `body` gives as a distance in the head's
/// units, negative inside.
Grown Grow(const figures::Locks& style,
           const std::function<float(Vector3)>& body);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_HAIR_H_
