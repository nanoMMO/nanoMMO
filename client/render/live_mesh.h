#ifndef NANOMMO_CLIENT_RENDER_LIVE_MESH_H_
#define NANOMMO_CLIENT_RENDER_LIVE_MESH_H_

#include <cstddef>
#include <vector>

#include <raylib.h>

namespace nanommo {

/// Mesh of loose triangles that is built again as it changes, in buffers of a
/// fixed size. The first upload makes them, before which it needs no window.
class LiveMesh {
 public:
  LiveMesh(int most_triangles, Shader shader);
  ~LiveMesh();

  LiveMesh(const LiveMesh&) = delete;
  LiveMesh& operator=(const LiveMesh&) = delete;

  void Clear();

  /// Counterclockwise from its front. Skipped once the buffers are full.
  void Add(Vector3 a, Vector3 b, Vector3 c, Vector3 normal, Color color);

  /// With the normal of its face.
  void Add(Vector3 a, Vector3 b, Vector3 c, Color color);

  void Upload();

  /// What the last upload had.
  void Draw() const;
  void Draw(const Shader& shader) const;

  /// As of now, which may be ahead of the last upload.
  int triangles() const { return static_cast<int>(positions_.size() / 9); }

 private:
  void MakeBuffers();

  int most_;
  Shader shader_;
  Model model_{};
  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  int uploaded_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_LIVE_MESH_H_
