#include "client/figures/outfits.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <tuple>
#include <type_traits>
#include <vector>

#include <meshoptimizer.h>
#include <raymath.h>

#include "client/figures/corner_marks.h"
#include "client/render/triangles.h"

namespace nanommo {

namespace {

constexpr std::size_t kKept = 256;

// Calls of Of(), more than the figures of a frame, which are drawn once all of
// them have their mesh.
constexpr int kInFrame = 1024;

template <typename T>
void Append(std::vector<T>& to, const std::vector<T>& from) {
  to.insert(to.end(), from.begin(), from.end());
}

template <typename Value, typename T>
Value* Copied(const std::vector<T>& values) {
  // UnloadMesh frees it, which calls for raylib's allocator.
  const std::size_t bytes = values.size() * sizeof(T);
  auto* copy = static_cast<Value*>(MemAlloc(static_cast<unsigned int>(bytes)));
  const auto from = std::as_bytes(std::span(values));
  std::ranges::copy(from, reinterpret_cast<std::byte*>(copy));
  return copy;
}

// The corners of the faces again, for a mesh with more than an index can count.
Skinned Unwelded(const Skinned& welded) {
  Skinned loose;
  for (const unsigned int corner : welded.faces) {
    loose.points.push_back(welded.points[corner]);
    loose.normals.push_back(welded.normals[corner]);
    loose.colors.push_back(welded.colors[corner]);
    loose.bones.push_back(welded.bones[corner]);
    loose.weights.push_back(welded.weights[corner]);
    loose.nths.push_back(welded.nths[corner]);
    loose.marks.push_back(welded.marks[corner]);
    if (!welded.rounded.empty()) {
      loose.rounded.push_back(welded.rounded[corner]);
    }
  }
  return loose;
}

// Numbers the corners of each face from 0 to 2, for the wires. Where faces that
// share a corner can't agree on the number, it's kept once for each.
Skinned Numbered(const Skinned& welded) {
  constexpr std::array<std::array<unsigned char, 3>, 6> kWays = {
      {{0, 1, 2}, {1, 2, 0}, {2, 0, 1}, {0, 2, 1}, {2, 1, 0}, {1, 0, 2}}};
  std::vector<std::array<std::optional<unsigned int>, 3>> kept(
      welded.points.size());
  Skinned numbered;
  for (std::size_t face = 0; face < welded.faces.size(); face += 3) {
    const auto corners = std::span(welded.faces).subspan(face, 3);
    const std::array<unsigned char, 3>& way =
        *std::ranges::min_element(kWays, {}, [&](const auto& way) {
          int added = 0;
          for (int i = 0; i < 3; ++i) {
            added += kept[corners[i]][way[i]] ? 0 : 1;
          }
          return added;
        });
    for (int i = 0; i < 3; ++i) {
      std::optional<unsigned int>& at = kept[corners[i]][way[i]];
      if (!at) {
        at = static_cast<unsigned int>(numbered.points.size());
        numbered.points.push_back(welded.points[corners[i]]);
        numbered.normals.push_back(welded.normals[corners[i]]);
        numbered.colors.push_back(welded.colors[corners[i]]);
        numbered.bones.push_back(welded.bones[corners[i]]);
        numbered.weights.push_back(welded.weights[corners[i]]);
        numbered.nths.push_back(way[i]);
        numbered.marks.push_back(welded.marks[corners[i]]);
        if (!welded.rounded.empty()) {
          numbered.rounded.push_back(welded.rounded[corners[i]]);
        }
      }
      numbered.faces.push_back(*at);
    }
  }
  return numbered;
}

// The rounded normals, on the side of their faces. world.frag takes the normal
// of a corner for that side alone, and neighbors share a rounded one, where
// flat ones would keep three corners for each face.
std::vector<Vector3> SharedNormals(const Mesh& mesh) {
  std::vector<Vector3> normals;
  normals.reserve(mesh.vertexCount);
  for (int i = 0; i < mesh.vertexCount; ++i) {
    const float* at = mesh.normals + 3 * i;
    const Vector3 flat{at[0], at[1], at[2]};
    if (mesh.texcoords2 == nullptr) {
      normals.push_back(flat);
      continue;
    }
    const Vector3 rounded = RoundedNormal(mesh.texcoords2 + 2 * i, flat);
    normals.push_back(Vector3DotProduct(rounded, flat) < 0.0f
                          ? Vector3Negate(rounded)
                          : rounded);
  }
  return normals;
}

std::vector<Vector4> Tangents(const Skinned& skinned) {
  std::vector<Vector4> tangents;
  tangents.reserve(skinned.nths.size());
  for (std::size_t i = 0; i < skinned.nths.size(); ++i) {
    tangents.push_back(CornerMark(skinned.nths[i], skinned.marks[i]));
  }
  return tangents;
}

Mesh Uploaded(const Skinned& welded) {
  const bool counted =
      welded.points.size() <= std::numeric_limits<uint16_t>::max();
  const Skinned& skinned = counted ? welded : Unwelded(welded);
  Mesh mesh{};
  mesh.vertexCount = static_cast<int>(skinned.points.size());
  mesh.triangleCount = static_cast<int>(welded.faces.size() / 3);
  mesh.vertices = Copied<float>(skinned.points);
  mesh.normals = Copied<float>(skinned.normals);
  mesh.colors = Copied<unsigned char>(skinned.colors);
  mesh.boneIndices = Copied<unsigned char>(skinned.bones);
  mesh.boneWeights = Copied<float>(skinned.weights);
  mesh.tangents = Copied<float>(Tangents(skinned));
  if (skinned.rounded.size() == skinned.points.size()) {
    mesh.texcoords2 = Copied<float>(skinned.rounded);
  }
  if (counted) {
    mesh.indices = Copied<uint16_t>(
        std::vector<uint16_t>(welded.faces.begin(), welded.faces.end()));
  }
  UploadMesh(&mesh, false);
  return mesh;
}

}  // namespace

Skinned Weld(const Mesh& mesh) {
  const auto corners = static_cast<std::size_t>(mesh.vertexCount);
  const std::vector<Vector3> normals = SharedNormals(mesh);
  std::vector<unsigned char> marks(corners, kWornMark);
  if (mesh.tangents != nullptr) {
    for (std::size_t i = 0; i < corners; ++i) {
      marks[i] = static_cast<unsigned char>(mesh.tangents[4 * i + 3]);
    }
  }
  std::vector<meshopt_Stream> streams = {
      {mesh.vertices, sizeof(Vector3), sizeof(Vector3)},
      {normals.data(), sizeof(Vector3), sizeof(Vector3)},
      {mesh.colors, sizeof(Color), sizeof(Color)},
      {mesh.boneIndices, 4, 4},
      {mesh.boneWeights, sizeof(Vector4), sizeof(Vector4)},
      {marks.data(), 1, 1}};
  if (mesh.texcoords2 != nullptr) {
    streams.push_back({mesh.texcoords2, sizeof(Vector2), sizeof(Vector2)});
  }
  std::vector<unsigned int> kept(corners);
  const std::size_t count = meshopt_generateVertexRemapMulti(
      kept.data(), nullptr, corners, corners, streams.data(), streams.size());
  Skinned welded;
  const auto keep = [&](auto& to, const void* from) {
    using T = std::decay_t<decltype(to[0])>;
    to.resize(count);
    meshopt_remapVertexBuffer(to.data(), from, corners, sizeof(T), kept.data());
  };
  keep(welded.points, mesh.vertices);
  keep(welded.normals, normals.data());
  keep(welded.colors, mesh.colors);
  keep(welded.bones, mesh.boneIndices);
  keep(welded.weights, mesh.boneWeights);
  keep(welded.marks, marks.data());
  if (mesh.texcoords2 != nullptr) {
    keep(welded.rounded, mesh.texcoords2);
  }
  welded.faces.resize(corners);
  meshopt_optimizeVertexCache(welded.faces.data(), kept.data(), corners, count);
  return Numbered(welded);
}

Outfits::~Outfits() {
  for (const auto& [key, outfit] : outfits_) {
    UnloadMesh(outfit.mesh);
  }
}

const Mesh& Outfits::Of(const std::vector<Part>& parts) {
  std::vector<std::tuple<unsigned int, unsigned int, bool>> key;
  key.reserve(parts.size());
  for (const auto& [mesh, color, worn] : parts) {
    key.emplace_back(mesh->vaoId, ColorToInt(color), worn);
  }
  if (const auto known = outfits_.find(key); known != outfits_.end()) {
    known->second.drawn = ++drawn_;
    return known->second.mesh;
  }
  if (outfits_.size() >= kKept) {
    const auto oldest = std::ranges::min_element(
        outfits_, {}, [](const auto& entry) { return entry.second.drawn; });
    if (drawn_ - oldest->second.drawn > kInFrame) {
      UnloadMesh(oldest->second.mesh);
      outfits_.erase(oldest);
    }
  }
  Skinned joined;
  const bool rounded = std::ranges::all_of(
      parts, [](const Part& part) { return part.mesh->texcoords2 != nullptr; });
  for (const auto& [mesh, color, worn] : parts) {
    Skinned& part = parts_[mesh->vaoId];
    if (part.faces.empty()) {
      part = Weld(*mesh);
    }
    const auto first = static_cast<unsigned int>(joined.points.size());
    for (const unsigned int corner : part.faces) {
      joined.faces.push_back(first + corner);
    }
    for (const Color& corner : part.colors) {
      joined.colors.push_back(ColorTint(corner, color));
    }
    Append(joined.points, part.points);
    Append(joined.normals, part.normals);
    Append(joined.bones, part.bones);
    Append(joined.weights, part.weights);
    Append(joined.nths, part.nths);
    for (const unsigned char mark : part.marks) {
      joined.marks.push_back(mark == kWornMark && !worn ? kCleanMark : mark);
    }
    if (rounded) {
      for (const Vector2& corner : part.rounded) {
        joined.rounded.push_back({corner.x, TintRounded(corner.y, color)});
      }
    }
  }
  return outfits_.emplace(key, Outfit{Uploaded(joined), ++drawn_})
      .first->second.mesh;
}

}  // namespace nanommo
