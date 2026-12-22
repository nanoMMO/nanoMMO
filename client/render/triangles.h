#ifndef NANOMMO_CLIENT_RENDER_TRIANGLES_H_
#define NANOMMO_CLIENT_RENDER_TRIANGLES_H_

#include <array>
#include <vector>

#include <raylib.h>

namespace nanommo {

/// A triangle, in a color of its own.
struct Face {
  Vector3 a;
  Vector3 b;
  Vector3 c;
  Color color;
};

/// Out of the side where the corners go anticlockwise, which OpenGL draws.
Vector3 FaceNormal(Vector3 a, Vector3 b, Vector3 c);

/// Turns the corners to face away from inside.
void AddFacing(std::vector<Face>& faces, Vector3 a, Vector3 b, Vector3 c,
               Vector3 inside, Color color);

/// Corners aren't shared, which lights each triangle flat.
class Triangles {
 public:
  void Add(Vector3 a, Vector3 b, Vector3 c, Color color);

  /// With a normal and a color at each corner.
  void Add(const std::array<Vector3, 3>& corners,
           const std::array<Vector3, 3>& normals,
           const std::array<Color, 3>& colors);

  int size() const { return static_cast<int>(colors_.size() / 12); }

  std::array<Vector3, 3> Corners(int triangle) const;

  /// Makes room for what Light and Sway set, which world.vert takes in place of
  /// a tangent. Light may then run on several threads.
  void Prepare();

  /// The lamplight on a corner, and how shut in from the sky it is.
  void Light(int corner, float lamp, float shut);

  /// In meters east and south, as far as the wind moves the corner.
  void Sway(int corner, Vector2 most);

  /// A mesh for LoadModelFromMesh.
  Mesh Upload() const;

 private:
  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  std::vector<float> extras_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_TRIANGLES_H_
