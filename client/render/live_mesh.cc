#include "client/render/live_mesh.h"

#include <raymath.h>
#include <rlgl.h>

#include "client/render/triangles.h"

namespace nanommo {

LiveMesh::LiveMesh(int most_triangles, Shader shader)
    : most_(most_triangles), shader_(shader) {}

// UnloadModel leaves the shader alone.
LiveMesh::~LiveMesh() {
  if (model_.meshCount > 0) {
    UnloadModel(model_);
  }
}

void LiveMesh::MakeBuffers() {
  const auto floats = [corners = 3 * most_](int each) {
    return static_cast<float*>(
        MemAlloc(static_cast<unsigned int>(corners * each * sizeof(float))));
  };
  Mesh mesh{};
  mesh.vertexCount = 3 * most_;
  mesh.triangleCount = most_;
  mesh.vertices = floats(3);
  mesh.normals = floats(3);
  mesh.colors = static_cast<unsigned char*>(
      MemAlloc(static_cast<unsigned int>(3 * most_ * 4)));
  // All 0, for world.vert and round.glsl. Without them the shader reads what
  // the last mesh left there.
  mesh.tangents = floats(4);
  mesh.texcoords2 = floats(2);
  UploadMesh(&mesh, true);
  model_ = LoadModelFromMesh(mesh);
  model_.materials[0].shader = shader_;
}

void LiveMesh::Clear() {
  positions_.clear();
  normals_.clear();
  colors_.clear();
}

void LiveMesh::Add(Vector3 a, Vector3 b, Vector3 c, Vector3 normal,
                   Color color) {
  if (triangles() >= most_) {
    return;
  }
  for (const Vector3& corner : {a, b, c}) {
    positions_.insert(positions_.end(), {corner.x, corner.y, corner.z});
    normals_.insert(normals_.end(), {normal.x, normal.y, normal.z});
    colors_.insert(colors_.end(), {color.r, color.g, color.b, color.a});
  }
}

void LiveMesh::Add(Vector3 a, Vector3 b, Vector3 c, Color color) {
  Add(a, b, c, FaceNormal(a, b, c), color);
}

void LiveMesh::Upload() {
  uploaded_ = triangles();
  if (uploaded_ == 0) {
    return;
  }
  if (model_.meshCount == 0) {
    MakeBuffers();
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

void LiveMesh::Draw() const { Draw(shader_); }

void LiveMesh::Draw(const Shader& shader) const {
  if (uploaded_ == 0) {
    return;
  }
  Mesh shown = model_.meshes[0];
  shown.vertexCount = 3 * uploaded_;
  shown.triangleCount = uploaded_;
  Material material = model_.materials[0];
  material.shader = shader;
  DrawMesh(shown, material, MatrixIdentity());
}

}  // namespace nanommo
