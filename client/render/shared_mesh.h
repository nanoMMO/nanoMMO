#ifndef NANOMMO_CLIENT_RENDER_SHARED_MESH_H_
#define NANOMMO_CLIENT_RENDER_SHARED_MESH_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

namespace nanommo {

/// Indexed mesh of at most 65536 corners, which its faces share. See Triangles
/// for faces with separate corners.
class SharedMesh {
 public:
  /// Index of the new corner.
  int Add(Vector3 at, Vector3 normal, Color color);
  /// Counterclockwise from the front.
  void Face(int a, int b, int c);

  bool empty() const { return indices_.empty(); }
  int corners() const { return static_cast<int>(positions_.size() / 3); }

  Mesh Upload() const;

 private:
  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  std::vector<uint16_t> indices_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_SHARED_MESH_H_
