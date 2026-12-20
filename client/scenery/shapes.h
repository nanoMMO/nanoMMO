#ifndef NANOMMO_CLIENT_SCENERY_SHAPES_H_
#define NANOMMO_CLIENT_SCENERY_SHAPES_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"

namespace nanommo {

/// The alpha of a colour that's a window, which the world's shader lights
/// from inside as night falls, and draws as solid.
inline constexpr unsigned char kLamplit = 251;

/// Where a building stands and which way it faces, which turns its own
/// metres, x to the right of its front, y up and z out of its front, into
/// the land's.
struct Frame {
  Vector3 origin{};
  Vector3 right{1.0f, 0.0f, 0.0f};
  Vector3 ahead{0.0f, 0.0f, -1.0f};

  Vector3 At(float x, float y, float z) const {
    return {origin.x + x * right.x + z * ahead.x, origin.y + y,
            origin.z + x * right.z + z * ahead.z};
  }
};

/// At the place, its front facing `yaw` radians clockwise from north.
Frame FrameAt(Vector3 origin, float yaw);

/// The colour, a share of it lighter or darker, keeping its alpha.
Color Shade(Color color, float shade);

/// The colour of 0xRRGGBBAA, with the alpha given, such as kLamplit.
Color ColorOf(uint32_t rgba, unsigned char alpha = 255);

/// A number from 0 to 1 that the seed and the two others roll, the same on
/// each machine.
float Roll(uint32_t seed, int i, int die);

/// A stone of the colour, a little lighter or darker by the dice.
Color Stone(Color color, uint32_t seed, int i);

/// A solid between two outlines of as many corners each, such as a block or
/// a frustum, convex, its sides in the colour, its top in `top`, and its
/// bottom, if `bottom`, in the sides' colour.
void AddSolid(std::vector<Face>& faces, const std::vector<Vector3>& low,
              const std::vector<Vector3>& high, Color sides, Color top,
              bool bottom = true);

/// A block of the frame's, from the corner `low` to the corner `high`.
void AddBox(std::vector<Face>& faces, const Frame& frame, Vector3 low,
            Vector3 high, Color color);

/// A block of the frame's, from the corner `low` to the corner `high`, its
/// top in a colour of its own.
void AddBox(std::vector<Face>& faces, const Frame& frame, Vector3 low,
            Vector3 high, Color sides, Color top);

/// A square bar from one place to the other, `half` either side of the line
/// between them, its sides turned to the frame's.
void AddBar(std::vector<Face>& faces, Vector3 from, Vector3 to, float half,
            Color color);

/// The corners of a circle round the middle, level, of that many sides,
/// turned by `turn` radians from the frame's right.
std::vector<Vector3> Around(const Frame& frame, Vector3 middle, float radius,
                            int sides, float turn);

/// A cone from a level circle round `base` up to a point `height` over it.
void AddCone(std::vector<Face>& faces, const Frame& frame, Vector3 base,
             float radius, float height, int sides, float turn, Color color,
             Color under);

/// A small round thing, such as an apple, as eight faces.
void AddKnob(std::vector<Face>& faces, Vector3 at, float radius, Color color);

/// The height of the highest face over the place, in metres, or `none` for
/// a place under no face.
float HighestOver(const std::vector<Face>& faces, float x, float z, float none);

/// A flat face of four corners, seen from the side `out` points to.
void AddPanel(std::vector<Face>& faces, Vector3 a, Vector3 b, Vector3 c,
              Vector3 d, Vector3 out, Color color);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_SHAPES_H_
