#ifndef NANOMMO_CLIENT_RENDER_TRIANGLES_H_
#define NANOMMO_CLIENT_RENDER_TRIANGLES_H_

#include <array>
#include <utility>
#include <vector>

#include <raylib.h>

namespace nanommo {

/// A triangle in one color.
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

/// A corner's rounded normal and its color among its neighbors', as two whole
/// numbers that a float holds, for a mesh's texcoords2. `sheen` marks hair and
/// what else takes a band of light under the looks of style.h.
void PackRounded(Vector3 normal, Color color, bool sheen, float* packed);

/// Packs the same two numbers for a corner that stands in the ground, with the
/// ground's color there, to 5 or 6 bits a channel, and how high over it the
/// corner is. The second is below 0, which tells the two apart.
void PackGrounded(Vector3 normal, Color ground, float over, float* packed);

/// A color as PackRounded packs it, tinted as raylib's ColorTint would.
float TintRounded(float packed, Color tint);

/// Gives each corner a second normal and color in the mesh's texcoords2,
/// averaged over the faces that meet there less than kCrease apart, which
/// lights a shape of many faces as one round one. A mesh with indices is left
/// as it is.
void RoundNormals(Mesh* mesh);

/// Corners aren't shared, which lights each triangle flat.
class Triangles {
 public:
  /// A round mass that triangles are a part of, as a tree's crown is. Under
  /// the looks of style.h they're lit as a ball about its middle, in its color.
  struct Ball {
    Vector3 middle{};
    Color color = WHITE;
  };

  /// The ground under a corner of what stands in it, which world.frag blends
  /// it into. The height over it is in meters for a trunk of the usual girth,
  /// and is held between -0.5 and 5.8.
  struct Ground {
    Color color = WHITE;
    Vector3 up{0.0f, 1.0f, 0.0f};
    float over = 0.0f;
  };

  void Add(Vector3 a, Vector3 b, Vector3 c, Color color);

  void Add(Vector3 a, Vector3 b, Vector3 c, Color color, const Ball& ball);

  /// With a normal and a color at each corner.
  void Add(const std::array<Vector3, 3>& corners,
           const std::array<Vector3, 3>& normals,
           const std::array<Color, 3>& colors);

  int size() const { return static_cast<int>(colors_.size() / 12); }

  std::array<Vector3, 3> Corners(int triangle) const;

  /// Of its first corner.
  Color ColorOf(int triangle) const;

  /// Has a triangle in one color blend into the ground.
  void Bury(int triangle, const std::array<Ground, 3>& grounds);

  /// Round so many triangles from `first` on.
  BoundingBox Box(int first, int count) const;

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
  /// By the first corner of a triangle that's a part of one.
  std::vector<std::pair<int, Ball>> balls_;
  std::vector<std::pair<int, std::array<Ground, 3>>> grounds_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_TRIANGLES_H_
