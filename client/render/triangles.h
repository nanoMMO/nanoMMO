#ifndef NANOMMO_CLIENT_RENDER_TRIANGLES_H_
#define NANOMMO_CLIENT_RENDER_TRIANGLES_H_

#include <raylib.h>

#include <array>
#include <vector>

namespace nanommo {

/// A triangle, in a colour of its own.
struct Face {
  Vector3 a;
  Vector3 b;
  Vector3 c;
  Color color;
};

/// Pointing out of the side where the corners go anticlockwise, which is the
/// side OpenGL draws.
Vector3 FaceNormal(Vector3 a, Vector3 b, Vector3 c);

/// Adds the triangle, its corners turned so that it faces away from inside.
void AddFacing(std::vector<Face>& faces, Vector3 a, Vector3 b, Vector3 c,
               Vector3 inside, Color color);

/// Triangles that share no corners, so that each has its face's normal, and
/// the light shades each face flat, like a low-poly model.
class Triangles {
 public:
  void Add(Vector3 a, Vector3 b, Vector3 c, Color color);

  /// A triangle with a normal and a colour of its own at each corner, which
  /// the light and the colour blend across.
  void Add(const std::array<Vector3, 3>& corners,
           const std::array<Vector3, 3>& normals,
           const std::array<Color, 3>& colors);

  int size() const { return static_cast<int>(colors_.size() / 12); }

  /// Hands them to the GPU, as a mesh for LoadModelFromMesh.
  Mesh Upload() const;

 private:
  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_TRIANGLES_H_
