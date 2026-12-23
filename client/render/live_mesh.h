#ifndef NANOMMO_CLIENT_RENDER_LIVE_MESH_H_
#define NANOMMO_CLIENT_RENDER_LIVE_MESH_H_

#include <vector>

#include <raylib.h>

namespace nanommo {

/// Mesh of loose triangles that is built again as it changes, in buffers of a
/// fixed size.
class LiveMesh {
 public:
  LiveMesh(int most_triangles, Shader shader);
  ~LiveMesh();

  LiveMesh(const LiveMesh&) = delete;
  LiveMesh& operator=(const LiveMesh&) = delete;

  void Clear();

  /// Counterclockwise from its front. Skipped once the buffers are full.
  void Add(Vector3 a, Vector3 b, Vector3 c, Vector3 normal, Color color);

  void Upload();

  void Draw() const;

  /// As of the last upload.
  int triangles() const { return shown_ / 3; }

 private:
  std::size_t most_;
  Model model_{};
  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  int shown_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_LIVE_MESH_H_
