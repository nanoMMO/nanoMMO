#ifndef NANOMMO_CLIENT_RENDER_CUBE_H_
#define NANOMMO_CLIENT_RENDER_CUBE_H_

#include <raylib.h>

#include "client/render/triangles.h"

namespace nanommo {

/// kSpire is a standing stone, kRock a low-poly boulder. The others from
/// kRingStone on are parts of a tower.
enum class Shape {
  kBox,
  kDisc,
  kSpire,
  kRock,
  kCrystal,
  kRingStone,
  kHorn,
  kTip,
  kBanner
};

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

/// From the unit shape to the world, at a time for one that drifts.
Matrix PlaceOf(const Cube& cube, float seconds);

/// Unit size, centered at the origin.
Triangles Block();

Triangles Disc();

Triangles Spire();

Triangles Crystal();

/// A beveled stone of a round wall, an eighth of the way around, with the
/// front ahead on z.
///
/// ```
///      ___-----___     0.5 from the axis, for a wall 1 m across
///     |           |
///      \         /     z = 0 at kRingMiddle from the axis
///       \_-----_/
/// ```
Triangles RingStone();
inline constexpr int kRingStones = 8;
inline constexpr float kRingMiddle = 0.41f;

/// The lower half of a claw, which leans out by kHornOut from the foot to the
/// head, and the upper half, whose point leans back in by kTipIn.
Triangles Horn();
inline constexpr float kHornOut = 0.5f;
/// Of the head, for a foot 1 m across.
inline constexpr float kHornHead = 0.7f;
Triangles HornTip();
inline constexpr float kTipIn = 1.0f;

/// A cloth with two tails, thin on z.
Triangles Swallowtail();

/// By the shape. kRock has a sphere of raylib in place of these.
Triangles MeshOf(Shape shape);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CUBE_H_
