#ifndef NANOMMO_CLIENT_RENDER_CUBE_H_
#define NANOMMO_CLIENT_RENDER_CUBE_H_

#include <raylib.h>

#include "client/render/triangles.h"

namespace nanommo {

/// kSpire is a standing stone, kRock a low-poly boulder.
enum class Shape { kBox, kDisc, kSpire, kRock, kCrystal };

struct Cube {
  Vector3 position{0.0f, 0.0f, 0.0f};
  Vector3 size{1.0f, 1.0f, 1.0f};
  Color color = WHITE;
  Shape shape = Shape::kBox;
  /// Strength of the cut stone pattern, [0, 1].
  float stone = 0.0f;
  /// Degrees about the y axis.
  float yaw = 0.0f;
  /// Animates it with bobbing and occasional flips.
  bool drifts = false;
  /// Emission. 0 for none.
  float glow = 0.0f;
  /// The texture repeats after `tile` meters.
  Texture2D texture{};
  float tile = 0.0f;
};

/// Unit size, centered at the origin.
Triangles Block();

Triangles Disc();

Triangles Spire();

Triangles Crystal();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CUBE_H_
