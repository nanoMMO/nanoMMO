#ifndef NANOMMO_CLIENT_RENDER_MESH_PASS_H_
#define NANOMMO_CLIENT_RENDER_MESH_PASS_H_

#include <array>
#include <span>
#include <utility>

#include <raylib.h>

namespace nanommo {

/// Draws meshes one after the other, as raylib's DrawMesh() does.
///
/// DrawMesh() sends the matrices, the tint and the textures again for each
/// mesh, and unbinds them after it. The pass sends what differs from the mesh
/// before, which for the ground and the houses of a land are their vertices.
///
/// Create it inside BeginMode3D() or a shadow map's Begin(), which set the
/// camera. Uniforms can change in between. Other drawing waits until it ends.
class MeshPass {
 public:
  /// A part of a mesh, as the first triangle and how many there are.
  using Run = std::pair<int, int>;

  struct Work {
    int draws = 0;
    int triangles = 0;
  };

  MeshPass();
  ~MeshPass();

  MeshPass(const MeshPass&) = delete;
  MeshPass& operator=(const MeshPass&) = delete;

  /// Of the meshes after it, which stand at the origin without one.
  void Place(const Matrix& at);

  /// Leaves out cube maps.
  void Draw(const Mesh& mesh, const Material& material);
  void Draw(const Mesh& mesh, const Material& material,
            std::span<const Run> runs);
  /// In white, without a texture.
  void Draw(const Mesh& mesh, const Shader& shader);
  /// In white.
  void Draw(const Mesh& mesh, const Shader& shader, const Texture2D& texture,
            std::span<const Run> runs);

  const Work& work() const { return work_; }

 private:
  /// What a material binds.
  struct Surface {
    Shader shader{};
    Color tint = WHITE;
    /// MAX_MATERIAL_MAPS, which raylib.h doesn't have. 0 for those without.
    std::array<unsigned int, 12> textures{};
  };

  static Surface SurfaceOf(const Material& material);
  void Use(const Surface& surface);
  void SendPlace() const;
  void Unbind() const;
  /// Binds the vertices.
  void Take(const Mesh& mesh);
  void DrawRuns(const Mesh& mesh, const Surface& surface,
                std::span<const Run> runs);
  void DrawRun(const Mesh& mesh, Run run);

  Matrix at_;
  /// Without a shader before the first mesh.
  Surface bound_;
  /// The constant of ResetExtras() is lost.
  bool extras_stale_ = true;
  Work work_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_MESH_PASS_H_
