#include "client/figures/outfits.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

#include <meshoptimizer.h>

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

// Its faces' corners again, for a mesh with more than an index can count.
Skinned Unwelded(const Skinned& welded) {
  Skinned loose;
  for (const unsigned int corner : welded.faces) {
    loose.points.push_back(welded.points[corner]);
    loose.normals.push_back(welded.normals[corner]);
    loose.colors.push_back(welded.colors[corner]);
    loose.bones.push_back(welded.bones[corner]);
    loose.weights.push_back(welded.weights[corner]);
    loose.nths.push_back(welded.nths[corner]);
    if (!welded.rounded.empty()) {
      loose.rounded.push_back(welded.rounded[corner]);
    }
  }
  return loose;
}

// Numbers the corners of each face from 0 to 2, for the wires. Where faces that
// share a corner can't agree on its number, it's kept once for each.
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
        if (!welded.rounded.empty()) {
          numbered.rounded.push_back(welded.rounded[corners[i]]);
        }
      }
      numbered.faces.push_back(*at);
    }
  }
  return numbered;
}

// As world.vert reads them, by the 2 at the end.
std::vector<Vector4> Tangents(const std::vector<unsigned char>& nths) {
  std::vector<Vector4> tangents;
  tangents.reserve(nths.size());
  for (const unsigned char nth : nths) {
    tangents.push_back({nth == 0 ? 1.0f : 0.0f, nth == 1 ? 1.0f : 0.0f,
                        nth == 2 ? 1.0f : 0.0f, 2.0f});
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
  mesh.tangents = Copied<float>(Tangents(skinned.nths));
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
  const std::array<meshopt_Stream, 5> streams = {
      {{mesh.vertices, sizeof(Vector3), sizeof(Vector3)},
       {mesh.normals, sizeof(Vector3), sizeof(Vector3)},
       {mesh.colors, sizeof(Color), sizeof(Color)},
       {mesh.boneIndices, 4, 4},
       {mesh.boneWeights, sizeof(Vector4), sizeof(Vector4)}}};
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
  keep(welded.normals, mesh.normals);
  keep(welded.colors, mesh.colors);
  keep(welded.bones, mesh.boneIndices);
  keep(welded.weights, mesh.boneWeights);
  // Corners that are one by the rest have one rounded normal too, and the
  // weld stays as it is without them.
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
  std::vector<std::pair<unsigned int, unsigned int>> key;
  key.reserve(parts.size());
  for (const auto& [mesh, color] : parts) {
    key.emplace_back(mesh->vaoId, ColorToInt(color));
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
  const bool rounded = std::ranges::all_of(parts, [](const Part& part) {
    return part.first->texcoords2 != nullptr;
  });
  for (const auto& [mesh, color] : parts) {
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
