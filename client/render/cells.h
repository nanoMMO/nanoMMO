#ifndef NANOMMO_CLIENT_RENDER_CELLS_H_
#define NANOMMO_CLIENT_RENDER_CELLS_H_

#include <cstdint>
#include <span>
#include <vector>

#include <raylib.h>

namespace nanommo {

/// A box of the corruption with a square outer face, drawn by cells.frag.
struct Cuboid {
  enum class Kind : uint8_t {
    kBlack,
    /// Keeps the color of the surface that it covers.
    kCut,
    /// Paper without ink.
    kBare,
    /// Outer face without a fill.
    kFrame,
    /// Outer face in the color of the hairlines, times the color.
    kLit,
  };

  /// Edges of the outer face.
  enum Edge : uint8_t { kRight = 1, kLeft = 2, kTop = 4, kBottom = 8 };

  Kind kind = Kind::kBlack;
  Vector3 middle{};
  Vector3 half{};
  /// Outward axis, 0 to 2, and its sign.
  int axis = 1;
  float side = 1.0f;
  Color color = WHITE;
  int bone = 0;
  /// Distance of a step outward.
  float pitch = 0.05f;
  /// Distance that it comes out of the surface as it appears.
  float rise = 0.05f;
  /// [0, 1]. Drives the movement and the order in which cells dissolve.
  float dice = 0.0f;
  /// Growth at which the cell appears, [0, 1].
  float from = 0.0f;
  /// Edges with a hairline.
  uint8_t edges = 0;
};

/// Index of a component of Vector3.
float& Axis(Vector3& v, int axis);
float Axis(const Vector3& v, int axis);

/// Without the inner faces.
Mesh MeshOf(std::span<const Cuboid> cells);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CELLS_H_
