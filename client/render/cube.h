#ifndef NANOMMO_CLIENT_RENDER_CUBE_H_
#define NANOMMO_CLIENT_RENDER_CUBE_H_

#include <raylib.h>

#include "client/render/triangles.h"

namespace nanommo {

/// A spire is a standing stone, and a rock a low ball of a few faces.
enum class Shape { kBox, kDisc, kSpire, kRock, kCrystal };

struct Cube {
  Vector3 position{0.0f, 0.0f, 0.0f};
  Vector3 size{1.0f, 1.0f, 1.0f};
  Color color = WHITE;
  Shape shape = Shape::kBox;
  /// From 0 to 1, the grain, edges and courses of cut stone.
  float stone = 0.0f;
  /// In degrees, about the up axis.
  float yaw = 0.0f;
  /// Bobs, turns and flips over now and then.
  bool drifts = false;
  /// The light it gives off, or 0 for none.
  float glow = 0.0f;
  /// Repeated each tile meters.
  Texture2D texture{};
  float tile = 0.0f;
};

/// These are a unit across and a unit tall, around their middle.
Triangles Block();

Triangles Disc();

Triangles Spire();

Triangles Crystal();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CUBE_H_
