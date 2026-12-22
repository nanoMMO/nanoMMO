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

std::array<Vector3, 3> Triangles::Corners(int triangle) const {
  std::array<Vector3, 3> corners;
  for (int k = 0; k < 3; ++k) {
    const float* at =
        &positions_[9 * static_cast<std::size_t>(triangle) + 3 * k];
    corners.at(k) = {at[0], at[1], at[2]};
  }
  return corners;
}

void Triangles::Prepare() { extras_.resize(colors_.size()); }

void Triangles::Light(int corner, float lamp, float shut) {
  extras_[4 * static_cast<std::size_t>(corner)] = lamp;
  extras_[4 * static_cast<std::size_t>(corner) + 1] = shut;
}

void Triangles::Sway(int corner, Vector2 most) {
  extras_[4 * static_cast<std::size_t>(corner) + 2] = most.x;
  extras_[4 * static_cast<std::size_t>(corner) + 3] = most.y;
}

Mesh Triangles::Upload() const {
  Mesh mesh{};
  mesh.triangleCount = size();
  mesh.vertexCount = 3 * size();
  mesh.vertices = Copy(positions_);
  mesh.normals = Copy(normals_);
  mesh.colors = Copy(colors_);
  if (extras_.size() == colors_.size()) {
    mesh.tangents = Copy(extras_);
  }
  UploadMesh(&mesh, false);
  return mesh;
}

}  // namespace nanommo
