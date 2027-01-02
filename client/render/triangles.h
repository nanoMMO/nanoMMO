#ifndef NANOMMO_CLIENT_RENDER_TRIANGLES_H_
#define NANOMMO_CLIENT_RENDER_TRIANGLES_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/render/paged_list.h"

namespace nanommo {

struct Face {
  Vector3 a;
  Vector3 b;
  Vector3 c;
  Color color;
  /// Of the corners. BarkGrain() for bark. For leaves, an x of 1 at the widest
  /// part of a crown, for Triangles::Hem().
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

/// The normal that PackRounded() packed, or `flat` for a corner without one.
/// round.glsl has the same.
Vector3 RoundedNormal(const float* packed, Vector3 flat);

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

/// Copies `values` into an array of a Mesh, in raylib's memory, since
/// UnloadMesh() and UnloadModel() free it.
template <typename T>
T* MeshArray(const std::vector<T>& values) {
  const std::size_t bytes = std::max<std::size_t>(values.size(), 1) * sizeof(T);
  T* array = static_cast<T*>(MemAlloc(static_cast<unsigned int>(bytes)));
  std::ranges::copy(values, array);
  return array;
}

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

  /// The colors of the turf over the last triangle, which has those of the
  /// rock.
  void Cover(const std::array<Color, 3>& turf);

  /// Puts the last triangle's place on the limb into texcoords, which end with
  /// the last triangle that has one.
  void Grain(const std::array<Vector2, 3>& grain);

  /// Marks corners of the last triangle as at the widest part of a crown, where
  /// land_depth.frag lets more light through. UploadStill() has room for it.
  void Hem(const std::array<bool, 3>& corners);

  int size() const { return static_cast<int>(faces_.size()); }

  std::array<Vector3, 3> Corners(int triangle) const;

  /// Color of the triangle's first corner.
  Color ColorOf(int triangle) const;

  void Paint(int triangle, const std::array<Color, 3>& colors);

  /// Blends a triangle into the ground.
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

  /// As Upload(), in 36 bytes a corner in place of 52, for a mesh that stays as
  /// it is. Leaves the positions and colors in RAM.
  ///
  /// ```
  ///   position 12   normal 4, 10 bits each   color 4
  ///                 and 2 that are 0 at a hem and 1 elsewhere
  ///   light and sway 8, half floats          PackRounded 8
  /// ```
  Mesh UploadStill() const;

 private:
  /// In RAM alone.
  Mesh Copied() const;
  /// The places on limbs, in a buffer that ends with the last of them.
  void AddGrain(Mesh* mesh) const;

  struct Facet {
    std::array<Vector3, 3> corners;
    std::array<Color, 3> colors;
  };
  PagedList<Facet> faces_;
  std::vector<float> extras_;
  /// First vertex of the triangle, and the ball.
  PagedList<std::pair<int, Ball>> balls_;
  PagedList<std::pair<int, std::array<Ground, 3>>> grounds_;
  PagedList<std::pair<int, std::array<Color, 3>>> covers_;
  PagedList<std::pair<int, std::array<Vector2, 3>>> grains_;
  /// Corners.
  PagedList<int> hems_;
  /// Of the triangles that aren't flat.
  PagedList<std::pair<int, std::array<Vector3, 3>>> normals_;
};

/// Flat faces as a mesh, without the color of a ball or the ground.
Mesh UploadFaces(const std::vector<Face>& faces);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_TRIANGLES_H_
