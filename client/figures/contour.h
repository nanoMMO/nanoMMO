#ifndef NANOMMO_CLIENT_FIGURES_CONTOUR_H_
#define NANOMMO_CLIENT_FIGURES_CONTOUR_H_

#include <functional>
#include <vector>

#include <raylib.h>

namespace nanommo {

struct Contour {
  std::vector<Vector3> points;
  /// Three indexes into points a triangle.
  std::vector<unsigned int> faces;
};

/// Surface nets. The field is above 0 inside, and is sampled in parallel. The
/// points are in the middles of the cells that the surface runs through, for
/// the caller to pull onto it.
Contour ContourOf(const std::function<float(Vector3)>& field, Vector3 low,
                  Vector3 high, float cell);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_CONTOUR_H_
