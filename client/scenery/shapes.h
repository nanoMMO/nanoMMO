#ifndef NANOMMO_CLIENT_SCENERY_SHAPES_H_
#define NANOMMO_CLIENT_SCENERY_SHAPES_H_

#include <cstdint>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"

namespace nanommo {

/// The alpha of a window, which the world's shader lights from inside at night.
inline constexpr unsigned char kLamplit = 251;

/// In meters, x to the right of the front, y up and z out of the front.
struct Frame {
  Vector3 origin{};
  Vector3 right{1.0f, 0.0f, 0.0f};
  Vector3 ahead{0.0f, 0.0f, -1.0f};

  Vector3 At(float x, float y, float z) const {
    return {origin.x + x * right.x + z * ahead.x, origin.y + y,
            origin.z + x * right.z + z * ahead.z};
  }
};

/// In radians clockwise from north.
Frame FrameAt(Vector3 origin, float yaw);

Color Shade(Color color, float shade);

/// 0xRRGGBBAA.
Color ColorOf(uint32_t rgba, unsigned char alpha = 255);

/// From 0 to 1, the same on each machine.
float Roll(uint32_t seed, int i, int die);

Color Stone(Color color, uint32_t seed, int i);

/// The outlines have as many corners each, and are convex.
void AddSolid(std::vector<Face>& faces, const std::vector<Vector3>& low,
              const std::vector<Vector3>& high, Color sides, Color top,
              bool bottom = true);

void AddBox(std::vector<Face>& faces, const Frame& frame, Vector3 low,
            Vector3 high, Color color);

void AddBox(std::vector<Face>& faces, const Frame& frame, Vector3 low,
            Vector3 high, Color sides, Color top);

/// The half is half its width.
void AddBar(std::vector<Face>& faces, Vector3 from, Vector3 to, float half,
            Color color);

std::vector<Vector3> Around(const Frame& frame, Vector3 middle, float radius,
                            int sides, float turn);

void AddCone(std::vector<Face>& faces, const Frame& frame, Vector3 base,
             float radius, float height, int sides, float turn, Color color,
             Color under);

void AddKnob(std::vector<Face>& faces, Vector3 at, float radius, Color color);

/// A wedge of a ring round the frame's origin, between two angles in radians.
void AddSector(std::vector<Face>& faces, const Frame& frame, float from,
               float to, float inner, float outer, float low, float high,
               Color sides, Color top);

/// A solid of revolution whose rings are spread evenly from one end to the
/// other. It's `flat` times as deep along `up` as it's wide.
void AddTurned(std::vector<Face>& faces, Vector3 from, Vector3 to,
               std::span<const float> radii, int sides, Vector3 up, float flat,
               Color color);

/// An ellipsoid of the half extents in `size`.
void AddOval(std::vector<Face>& faces, Vector3 at, Vector3 size, int sides,
             Color color);

/// In meters, or none for a place under no face.
float HighestOver(const std::vector<Face>& faces, float x, float z, float none);

/// Seen from the side out points to.
void AddPanel(std::vector<Face>& faces, Vector3 a, Vector3 b, Vector3 c,
              Vector3 d, Vector3 out, Color color);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_SHAPES_H_
