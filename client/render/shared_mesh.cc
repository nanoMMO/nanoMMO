#include "client/render/shared_mesh.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace nanommo {

namespace {

// UnloadModel frees it, which calls for raylib's memory.
template <typename T>
T* Copied(const std::vector<T>& from) {
  T* to = static_cast<T*>(
      MemAlloc(static_cast<unsigned int>(from.size() * sizeof(T))));
  std::ranges::copy(from, to);
  return to;
}

}  // namespace

int SharedMesh::Add(Vector3 at, Vector3 normal, Color color) {
  positions_.insert(positions_.end(), {at.x, at.y, at.z});
  normals_.insert(normals_.end(), {normal.x, normal.y, normal.z});
  colors_.insert(colors_.end(), {color.r, color.g, color.b, color.a});
  return corners() - 1;
}

void SharedMesh::Face(int a, int b, int c) {
  for (const int corner : {a, b, c}) {
    indices_.push_back(static_cast<uint16_t>(corner));
  }
}

Mesh SharedMesh::Upload() const {
  Mesh mesh{};
  mesh.vertexCount = corners();
  mesh.triangleCount = static_cast<int>(indices_.size() / 3);
  mesh.vertices = Copied(positions_);
  mesh.normals = Copied(normals_);
  mesh.colors = Copied(colors_);
  mesh.indices = Copied(indices_);
  UploadMesh(&mesh, false);
  return mesh;
}

}  // namespace nanommo
