#ifndef NANOMMO_CLIENT_FIGURES_CORNER_MARKS_H_
#define NANOMMO_CLIENT_FIGURES_CORNER_MARKS_H_

#include <raylib.h>

#include "common/content/figures.pb.h"

namespace nanommo {

/// What the last number of a corner's tangent tells instanced.vert.
///
/// ```
///   2        skin and hair, which show no wear
///   3        hide, bone, and what wear.glsl tells by the color
///   4, 5, 6  cloth, leather and steel
///   7, 8, 9  a cloak, whose other numbers are the place on the cut, with the
///            corner of the face in the last one
/// ```
constexpr unsigned char kCleanMark = 2;
constexpr unsigned char kWornMark = 3;
constexpr unsigned char kCloakMark = 7;

constexpr unsigned char MarkOf(figures::Surface surface) {
  return static_cast<unsigned char>(kWornMark + surface);
}

/// The tangent of the corner `nth` of a face, from 0 to 2, which the wires of
/// the stats for nerds go by.
constexpr Vector4 CornerMark(int nth, unsigned char mark) {
  return {nth == 0 ? 1.0f : 0.0f, nth == 1 ? 1.0f : 0.0f,
          nth == 2 ? 1.0f : 0.0f, static_cast<float>(mark)};
}

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_CORNER_MARKS_H_
