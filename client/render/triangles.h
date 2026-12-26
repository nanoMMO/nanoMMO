#ifndef NANOMMO_CLIENT_RENDER_TRIANGLES_H_
#define NANOMMO_CLIENT_RENDER_TRIANGLES_H_

#include <array>
#include <utility>
#include <vector>

#include <raylib.h>

namespace nanommo {

struct Face {
  Vector3 a;
  Vector3 b;
  Vector3 c;
  Color color;
  /// Of the corners, from BarkGrain(), or 0 for what isn't bark.
  std::array<Vector2, 3> grain{};
};

/// Normal of a counterclockwise triangle, OpenGL's front face.
Vector3 FaceNormal(Vector3 a, Vector3 b, Vector3 c);

/// Fixes the winding so that the triangle faces away from `inside`.
void AddFacing(std::vector<Face>& faces, Vector3 a, Vector3 b, Vector3 c,
               Vector3 inside, Color color,
               const std::array<Vector2, 3>& grain = {});

/// Packs a smooth normal and a blended color into the two floats of texcoords2.
/// `sheen` marks surfaces such as hair for a highlight in the styles.
///
/// ```
///   packed[0]   (x * 4096 + y), negative with sheen
///               x, y are the octahedral normal in 12 bits each, 1 to 4095
///   packed[1]   r << 16 | g << 8 | b
/// ```
void PackRounded(Vector3 normal, Color color, bool sheen, float* packed);

/// Packs a corner that touches the ground.
///
/// ```
///   packed[0]   as PackRounded, without sheen
///   packed[1]   negative, the ground's color in 5 or 6 bits a channel and the
///               height over the ground
/// ```
void PackGrounded(Vector3 normal, Color ground, float over, float* packed);

/// Applies ColorTint() to a color packed by PackRounded().
float TintRounded(float packed, Color tint);

/// Adds smooth normals and colors to texcoords2, averaged over adjacent faces
/// within kCrease, for the styles. Skips indexed meshes.
void RoundNormals(Mesh* mesh);

/// Frees the copies in RAM that UploadMesh() leaves, for a mesh whose corners
/// aren't read again. Keeps the indices, since DrawMesh() goes by them. Not for
/// a mesh in Instances, which goes by the other pointers.
void FreeCopies(Mesh* mesh);

/// Mesh builder without shared vertices, which gives flat shading.
class Triangles {
 public:
  /// Sphere around a triangle, such as a tree crown. Styles shade by it.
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

  void Add(const std::array<Vector3, 3>& corners,
           const std::array<Vector3, 3>& normals,
           const std::array<Color, 3>& colors);

  /// Puts the last triangle's place on its limb into texcoords, which end with
  /// the last triangle that has one.
  void Grain(const std::array<Vector2, 3>& grain);

  int size() const { return static_cast<int>(colors_.size() / 12); }

  std::array<Vector3, 3> Corners(int triangle) const;

  /// Color of the triangle's first corner.
  Color ColorOf(int triangle) const;

  /// Blends a triangle of one color into the ground.
  void Bury(int triangle, const std::array<Ground, 3>& grounds);

  /// Bounds of `count` triangles from `first`.
  BoundingBox Box(int first, int count) const;

  /// Allocates the tangent attribute, light and sway in world.vert. Call before
  /// Light() and Sway(). Light() is then thread-safe for different corners.
  void Prepare();

  /// Baked lamplight, and ambient occlusion.
  void Light(int corner, float lamp, float shut);

  /// Maximum displacement by wind in meters, +x and +z.
  void Sway(int corner, Vector2 most);

  /// For LoadModelFromMesh(), which takes ownership.
  Mesh Upload() const;

 private:
  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  std::vector<float> extras_;
  /// First vertex of the triangle, and its ball.
  std::vector<std::pair<int, Ball>> balls_;
  std::vector<std::pair<int, std::array<Ground, 3>>> grounds_;
  std::vector<std::pair<int, std::array<Vector2, 3>>> grains_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_TRIANGLES_H_
