#include "client/render/live_mesh.h"

#include <raymath.h>
#include <rlgl.h>

namespace nanommo {

LiveMesh::LiveMesh(int most_triangles, Shader shader)
    : most_(3 * static_cast<std::size_t>(most_triangles)) {
  Mesh mesh{};
  mesh.vertexCount = 3 * most_triangles;
  mesh.triangleCount = most_triangles;
  mesh.vertices = static_cast<float*>(
      MemAlloc(static_cast<unsigned int>(most_ * 3 * sizeof(float))));
  mesh.normals = static_cast<float*>(
      MemAlloc(static_cast<unsigned int>(most_ * 3 * sizeof(float))));
  mesh.colors = static_cast<unsigned char*>(
      MemAlloc(static_cast<unsigned int>(most_ * 4)));
  UploadMesh(&mesh, true);
  model_ = LoadModelFromMesh(mesh);
  model_.materials[0].shader = shader;
}

// UnloadModel leaves the shader alone.
LiveMesh::~LiveMesh() { UnloadModel(model_); }

void LiveMesh::Clear() {
  positions_.clear();
  normals_.clear();
  colors_.clear();
}

void LiveMesh::Add(Vector3 a, Vector3 b, Vector3 c, Vector3 normal,
                   Color color) {
  if (positions_.size() + 9 > 3 * most_) {
    return;
  }
  for (const Vector3& corner : {a, b, c}) {
    positions_.insert(positions_.end(), {corner.x, corner.y, corner.z});
    normals_.insert(normals_.end(), {normal.x, normal.y, normal.z});
    colors_.insert(colors_.end(), {color.r, color.g, color.b, color.a});
  }
}

void LiveMesh::Upload() {
  shown_ = static_cast<int>(positions_.size() / 3);
  if (shown_ == 0) {
    return;
  }
  const Mesh& mesh = model_.meshes[0];
  UpdateMeshBuffer(mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION,
                   positions_.data(),
                   static_cast<int>(positions_.size() * sizeof(float)), 0);
  UpdateMeshBuffer(mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL,
                   normals_.data(),
                   static_cast<int>(normals_.size() * sizeof(float)), 0);
  UpdateMeshBuffer(mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR,
                   colors_.data(), static_cast<int>(colors_.size()), 0);
}

void LiveMesh::Draw() const {
  if (shown_ == 0) {
    return;
  }
  Mesh shown = model_.meshes[0];
  shown.vertexCount = shown_;
  shown.triangleCount = shown_ / 3;
  DrawMesh(shown, model_.materials[0], MatrixIdentity());
}

}  // namespace nanommo
