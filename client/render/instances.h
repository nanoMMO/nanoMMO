#ifndef NANOMMO_CLIENT_RENDER_INSTANCES_H_
#define NANOMMO_CLIENT_RENDER_INSTANCES_H_

#include <array>
#include <cstddef>
#include <functional>
#include <span>
#include <vector>

#include <raylib.h>
#include <raymath.h>

namespace nanommo {

/// Draws figures and small rigid meshes in one call per mesh, with their
/// matrices and colors in a texture that the passes of a frame share.
///
/// ```
///   Add()           records, each a mesh, a Look and the matrices
///     |
///   Send()          sorts them by mesh
///     |
///     |  RGBA32F, a record is 4 texels of Look and 3 per bone
///     v
///   Draw() -------> instances.glsl, texelFetch by gl_InstanceID and bone
///   per pass        a run of one mesh is a call
/// ```
class Instances {
 public:
  struct Look {
    Color color = WHITE;
    float emission = 0.0f;
    /// [0, 1]. A mesh above 0 has holes, and is drawn last with blending.
    float dissolve = 0.0f;
    /// The uniform of that name in world.frag. A figure is above 0.5.
    float rimmed = 0.0f;
    /// Strength of the cut stone pattern, [0, 1].
    float stone = 0.0f;
    /// Wet up to a height in the world, and burnt to coal in patches. [0, 1].
    float wet = 0.0f;
    float waterline = 0.0f;
    float charred = 0.0f;
    /// How much of a figure's edge of light is left out, [0, 1].
    float matte = 0.0f;
    /// Meters to a unit of the mesh, by which Wear() in wear.glsl marks
    /// cloth, steel and bone, or 0 for a mesh without marks. On an outfit they
    /// go on the parts that ask for them.
    float wear = 0.0f;
    /// Whether the marks are those of bone.
    bool bone = false;
    /// As Figure::water, for submerged.vert.
    Vector3 water{};
  };

  enum class Order {
    /// Fewest calls. Turns blending off for what is solid.
    kByMesh,
    /// For blended meshes, with the caller's blending.
    kAsAdded
  };

  struct Drawn {
    int calls = 0;
    int triangles = 0;
  };

  Instances() = default;
  ~Instances();

  Instances(const Instances&) = delete;
  Instances& operator=(const Instances&) = delete;

  void Clear();

  /// Starts a group of records that Draw() shows or skips as a whole. Returns
  /// the index of the group.
  int Group() { return ++group_; }

  /// Meters that the next records are moved down.
  void set_lowered(float meters) { lowered_ = meters; }

  /// `place` goes from the model to the world, after the bones.
  void Add(const Mesh& mesh, std::span<const Matrix> bones, const Matrix& place,
           const Look& look);
  void Add(const Mesh& mesh, const Matrix& place, const Look& look);

  /// Uploads the records for the draws until the next Clear().
  void Send(Order order = Order::kByMesh);

  enum class Blending {
    /// Off for what is solid.
    kOwn,
    kCallers
  };

  /// `shader` has a vertex shader with instances.glsl. Uses the camera of
  /// BeginMode3D().
  Drawn Draw(Shader shader, const std::function<bool(int group)>& shown = {},
             Blending mode = Blending::kOwn) const;

  bool empty() const { return records_.empty(); }

 private:
  /// The first texture unit past those that the other maps have.
  static constexpr int kSlot = 10;
  /// Texels to a row, as in instances.glsl.
  static constexpr int kWide = 1024;
  static constexpr int kLookTexels = 4;
  /// An upload into a texture that the GPU still reads would wait for it.
  static constexpr std::size_t kTextures = 6;

  struct Shape {
    unsigned int array = 0;
    int corners = 0;
    int triangles = 0;
    bool indexed = false;
    bool skinned = false;
    bool colored = false;
    bool tangents = false;
    bool rounded = false;
  };

  struct Record {
    Shape shape;
    int group = 0;
    bool blended = false;
    /// In texels_, and then in the texture.
    int first = 0;
    int size = 0;
  };

  struct Texture {
    unsigned int id = 0;
    int rows = 0;
  };

  void Append(const Mesh& mesh, bool skinned, const Look& look);
  void Append(const Matrix& matrix);

  static void SetDefaults(const Shape& shape);

  std::vector<Record> records_;
  std::vector<Vector4> texels_;
  std::vector<Vector4> sorted_;
  std::array<Texture, kTextures> textures_{};
  std::size_t sent_ = 0;
  Order order_ = Order::kByMesh;
  int group_ = -1;
  float lowered_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_INSTANCES_H_
