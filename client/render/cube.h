#ifndef NANOMMO_CLIENT_RENDER_CUBE_H_
#define NANOMMO_CLIENT_RENDER_CUBE_H_

#include <raylib.h>

#include "client/render/triangles.h"

namespace nanommo {

/// What a cube is drawn as, at its size: a box, a round slab, or a standing
/// stone that comes to a point.
/// A rock is a low ball, of a few faces, as wide and tall as its size, and a
/// crystal is six-sided and comes to a point at each end.
enum class Shape { kBox, kDisc, kSpire, kRock, kCrystal };

struct Cube {
  Vector3 position{0.0f, 0.0f, 0.0f};
  Vector3 size{1.0f, 1.0f, 1.0f};
  Color color = WHITE;
  Shape shape = Shape::kBox;
  /// Cut stone, from 0 for none to 1, with a grain, darker edges, and courses
  /// of blocks up what's tall.
  float stone = 0.0f;
  /// Turned about the up axis, in degrees.
  float yaw = 0.0f;
  /// Floats above where it is, bobbing, turning, and flipping over now and
  /// then, at moments of its own.
  bool drifts = false;
  /// Light of its own, added to what falls on it, so that it shows in the
  /// dark, as a gate's crystals do: 0 for none.
  float glow = 0.0f;
  /// A texture in place of the plain white one, such as a lobby's cobbles,
  /// repeated each `tile` metres.
  Texture2D texture{};
  float tile = 0.0f;
};

/// A disc a unit across and a unit tall, around its middle, with flat sides.
Triangles Disc();

/// A square stone a unit across and a unit tall, around its middle, a little
/// narrower towards the top, where it comes to a point.
Triangles Spire();

/// A crystal a unit across and a unit tall, around its middle, six-sided in
/// its middle third and pointed at each end.
Triangles Crystal();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CUBE_H_
