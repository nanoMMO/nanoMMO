#ifndef NANOMMO_CLIENT_RENDER_CELLS_H_
#define NANOMMO_CLIENT_RENDER_CELLS_H_

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include <raylib.h>

namespace nanommo {

/// A box of the corruption, drawn by cells.frag.
struct Cuboid {
  enum class Kind : uint8_t {
    kBlack,
    /// Outer face alone, in the light color of the cells times the color.
    kLit,
  };

  /// Edges of the outer face.
  enum Edge : uint8_t { kRight = 1, kLeft = 2, kTop = 4, kBottom = 8 };

  Kind kind = Kind::kBlack;
  Vector3 middle{};
  Vector3 half{};
  /// Outward axis, 0 to 2, and the sign.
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
  /// Edges of the outer face with a pale line.
  uint8_t edges = 0;
  /// With the inner face, which is left out otherwise.
  bool whole = false;
  /// Hangs over the ground and drifts by whole pitches.
  bool loose = false;
};

/// A corner of the skin of cells that lies on a body.
struct CellCorner {
  Vector3 at{};
  Vector3 normal{};
  std::array<unsigned char, 4> bones{};
  /// Of the second, third and fourth bone. The first has the rest.
  std::array<float, 3> weights{};
  /// As in Cuboid, the same for the corners of a triangle.
  float dice = 0.0f;
};

/// Component of a Vector3 by index.
float& Axis(Vector3& v, int axis);
float Axis(const Vector3& v, int axis);

/// Three corners of the skin per triangle.
Mesh MeshOf(std::span<const Cuboid> cells,
            std::span<const CellCorner> skin = {});

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CELLS_H_
