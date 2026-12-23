#include "client/render/cells.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>
#include <vector>

#include <raymath.h>

namespace nanommo {

namespace {

constexpr std::array<std::pair<float, float>, 6> kCorners = {{{-1.0f, -1.0f},
                                                              {1.0f, -1.0f},
                                                              {1.0f, 1.0f},
                                                              {-1.0f, -1.0f},
                                                              {1.0f, 1.0f},
                                                              {-1.0f, 1.0f}}};

template <typename T>
T* Copied(const std::vector<T>& from) {
  T* to = static_cast<T*>(MemAlloc(static_cast<unsigned int>(
      std::max<std::size_t>(from.size(), 1) * sizeof(T))));
  std::ranges::copy(from, to);
  return to;
}

}  // namespace

float& Axis(Vector3& v, int axis) {
  return axis == 0 ? v.x : axis == 1 ? v.y : v.z;
}

float Axis(const Vector3& v, int axis) {
  return axis == 0 ? v.x : axis == 1 ? v.y : v.z;
}

Mesh MeshOf(std::span<const Cuboid> cells) {
  std::vector<float> positions;
  std::vector<float> normals;
  std::vector<float> faces;
  std::vector<float> extents;
  std::vector<float> middles;
  std::vector<float> states;
  std::vector<unsigned char> colors;
  std::vector<unsigned char> bones;
  const auto add = [&](const Cuboid& cell, int axis, float side) {
    const int across = (axis + 1) % 3;
    const int along = (axis + 2) % 3;
    const bool outer = axis == cell.axis && side == cell.side;
    const float wide = Axis(cell.half, across);
    const float high = Axis(cell.half, along);
    Vector3 normal{};
    Axis(normal, axis) = side;
    for (std::size_t k = 0; k < kCorners.size(); ++k) {
      const auto& [u, v] = kCorners[side > 0.0f ? k : kCorners.size() - 1 - k];
      Vector3 at = cell.middle;
      Axis(at, axis) += side * Axis(cell.half, axis);
      Axis(at, across) += u * wide;
      Axis(at, along) += v * high;
      positions.insert(positions.end(), {at.x, at.y, at.z});
      normals.insert(normals.end(), {normal.x, normal.y, normal.z});
      faces.insert(faces.end(), {u * wide, v * high});
      extents.insert(extents.end(), {wide, high});
      middles.insert(middles.end(),
                     {cell.middle.x, cell.middle.y, cell.middle.z, cell.pitch});
      states.insert(states.end(),
                    {cell.dice, cell.from,
                     cell.side * static_cast<float>(cell.axis + 1), cell.rise});
      const int bits =
          16 * static_cast<int>(cell.kind) + (outer ? cell.edges : 0);
      colors.insert(colors.end(), {cell.color.r, cell.color.g, cell.color.b,
                                   static_cast<unsigned char>(bits)});
      bones.insert(bones.end(),
                   {static_cast<unsigned char>(cell.bone), 0, 0, 0});
    }
  };
  for (const Cuboid& cell : cells) {
    if (cell.kind >= Cuboid::Kind::kFrame) {
      add(cell, cell.axis, cell.side);
      continue;
    }
    for (int axis = 0; axis < 3; ++axis) {
      for (const float side : {-1.0f, 1.0f}) {
        if (axis != cell.axis || side == cell.side) {
          add(cell, axis, side);
        }
      }
    }
  }
  Mesh mesh{};
  mesh.vertexCount = static_cast<int>(positions.size() / 3);
  mesh.triangleCount = mesh.vertexCount / 3;
  mesh.vertices = Copied(positions);
  mesh.normals = Copied(normals);
  mesh.texcoords = Copied(faces);
  mesh.texcoords2 = Copied(extents);
  mesh.tangents = Copied(middles);
  mesh.colors = Copied(colors);
  mesh.boneIndices = Copied(bones);
  mesh.boneWeights = Copied(states);
  UploadMesh(&mesh, false);
  return mesh;
}

}  // namespace nanommo
