#include "client/render/triangles.h"

#include <algorithm>
#include <utility>
#include <vector>

#include <raymath.h>

namespace nanommo {

namespace {

template <typename T>
T* Copy(const std::vector<T>& values) {
  // UnloadMesh frees it, which calls for raylib's allocator.
  T* copy = static_cast<T*>(MemAlloc(values.size() * sizeof(T)));
  std::ranges::copy(values, copy);
  return copy;
}

}  // namespace

Vector3 FaceNormal(Vector3 a, Vector3 b, Vector3 c) {
  return Vector3Normalize(
      Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));
}

void AddFacing(std::vector<Face>& faces, Vector3 a, Vector3 b, Vector3 c,
               Vector3 inside, Color color) {
  const Vector3 middle =
      Vector3Scale(Vector3Add(Vector3Add(a, b), c), 1.0f / 3.0f);
  if (Vector3DotProduct(FaceNormal(a, b, c), Vector3Subtract(middle, inside)) <
      0.0f) {
    std::swap(b, c);
  }
  faces.push_back({.a = a, .b = b, .c = c, .color = color});
}

void Triangles::Add(Vector3 a, Vector3 b, Vector3 c, Color color) {
  const Vector3 normal = FaceNormal(a, b, c);
  for (const Vector3& corner : {a, b, c}) {
    positions_.insert(positions_.end(), {corner.x, corner.y, corner.z});
    normals_.insert(normals_.end(), {normal.x, normal.y, normal.z});
    colors_.insert(colors_.end(), {color.r, color.g, color.b, color.a});
  }
}

void Triangles::Add(const std::array<Vector3, 3>& corners,
                    const std::array<Vector3, 3>& normals,
                    const std::array<Color, 3>& colors) {
  for (std::size_t i = 0; i < 3; ++i) {
    positions_.insert(positions_.end(),
                      {corners[i].x, corners[i].y, corners[i].z});
    normals_.insert(normals_.end(), {normals[i].x, normals[i].y, normals[i].z});
    colors_.insert(colors_.end(),
                   {colors[i].r, colors[i].g, colors[i].b, colors[i].a});
  }
}

Mesh Triangles::Upload() const {
  Mesh mesh{};
  mesh.triangleCount = size();
  mesh.vertexCount = 3 * size();
  mesh.vertices = Copy(positions_);
  mesh.normals = Copy(normals_);
  mesh.colors = Copy(colors_);
  UploadMesh(&mesh, false);
  return mesh;
}

}  // namespace nanommo
