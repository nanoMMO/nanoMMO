#include "client/render/shared_mesh.h"

#include <cstdint>
#include <vector>

#include "client/render/triangles.h"

namespace nanommo {

namespace {}  // namespace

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
  mesh.vertices = MeshArray(positions_);
  mesh.normals = MeshArray(normals_);
  mesh.colors = MeshArray(colors_);
  mesh.indices = MeshArray(indices_);
  UploadMesh(&mesh, false);
  return mesh;
}

}  // namespace nanommo
