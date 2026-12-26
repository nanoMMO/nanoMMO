#include "client/scenery/far_land.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/shared_mesh.h"
#include "client/render/triangles.h"
#include "client/scenery/shapes.h"

namespace nanommo {

namespace {

// Grid cells of the terrain per cell of the mesh.
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
constexpr int kStep = 2;
#else
constexpr int kStep = 1;
#endif

// Meters. The sea hides ground below this.
constexpr float kDeepest = -4.0f;

// Corners of a mesh, below the most that 16 bits count, with room for a tree.
constexpr int kFull = 56000;

// Shares the corners of faces at the same place, with their mean normal.
// Leaves out faces that look down.
void AddSmooth(SharedMesh& mesh, const std::vector<Face>& faces) {
  constexpr float kDown = -0.55f;
  struct Corner {
    Vector3 normal{};
    Color color{};
    int nth = -1;
  };
  const auto less = [](const Vector3& a, const Vector3& b) {
    return std::tie(a.x, a.y, a.z) < std::tie(b.x, b.y, b.z);
  };
  std::map<Vector3, Corner, decltype(less)> corners(less);
  for (const Face& face : faces) {
    const Vector3 normal = FaceNormal(face.a, face.b, face.c);
    for (const Vector3& at : {face.a, face.b, face.c}) {
      Corner& corner = corners[at];
      corner.normal = Vector3Add(corner.normal, normal);
      corner.color = face.color;
    }
  }
  const auto nth = [&](const Vector3& at) {
    Corner& corner = corners.at(at);
    if (corner.nth < 0) {
      // Opposite faces cancel out.
      const Vector3 normal = Vector3Add(corner.normal, {0.0f, 1e-3f, 0.0f});
      corner.nth = mesh.Add(at, Vector3Normalize(normal), corner.color);
    }
    return corner.nth;
  };
  for (const Face& face : faces) {
    if (FaceNormal(face.a, face.b, face.c).y > kDown) {
      mesh.Face(nth(face.a), nth(face.b), nth(face.c));
    }
  }
}

// From the foot up into the leaves.
void AddTrunk(SharedMesh& mesh, const Chunk::Sketch& tree) {
  constexpr int kSides = 4;
  Vector3 middle{};
  for (const Face& face : tree.faces) {
    middle = Vector3Add(middle, face.a);
  }
  middle = Vector3Scale(
      middle, 1.0f / std::max(static_cast<float>(tree.faces.size()), 1.0f));
  std::array<std::array<int, kSides>, 2> rings{};
  for (int r = 0; r < 2; ++r) {
    const Vector3 at = r == 0 ? tree.foot : middle;
    const float wide = tree.girth * (r == 0 ? 1.2f : 0.5f);
    for (int k = 0; k < kSides; ++k) {
      const float turn = 2.0f * PI * static_cast<float>(k) / kSides;
      const Vector3 out{std::cos(turn), 0.0f, std::sin(turn)};
      rings[r][k] =
          mesh.Add(Vector3Add(at, Vector3Scale(out, wide)), out, tree.bark);
    }
  }
  for (int k = 0; k < kSides; ++k) {
    const int next = (k + 1) % kSides;
    mesh.Face(rings[0][k], rings[1][k], rings[1][next]);
    mesh.Face(rings[0][k], rings[1][next], rings[0][next]);
  }
}

BoundingBox BoxOf(const std::vector<Face>& faces) {
  BoundingBox box{{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
  for (const Face& face : faces) {
    for (const Vector3& at : {face.a, face.b, face.c}) {
      box.min = Vector3Min(box.min, at);
      box.max = Vector3Max(box.max, at);
    }
  }
  return box;
}

// Share of the ground color per corner of the terrain, less under trees. The
// shadow map ends far before them.
std::vector<float> ShadeUnder(const Terrain& terrain,
                              const std::vector<Chunk>& chunks) {
  constexpr float kDark = 0.55f;
  const int across = terrain.cells() + 1;
  std::vector<float> left(across * across, 1.0f);
  for (const Chunk& chunk : chunks) {
    for (const Chunk::Sketch& sketch : chunk.sketches) {
      const BoundingBox box = BoxOf(sketch.faces);
      const Vector3 middle = Vector3Lerp(box.min, box.max, 0.5f);
      const float reach =
          0.65f * std::max(box.max.x - box.min.x, box.max.z - box.min.z) +
          0.5f * Terrain::kCell;
      const auto first = [&](float at) {
        return std::max(static_cast<int>((at - reach + terrain.half_size()) /
                                         Terrain::kCell),
                        0);
      };
      const auto last = [&](float at) {
        return std::min(static_cast<int>((at + reach + terrain.half_size()) /
                                         Terrain::kCell),
                        across - 1);
      };
      for (int j = first(middle.z); j <= last(middle.z); ++j) {
        for (int i = first(middle.x); i <= last(middle.x); ++i) {
          const float away =
              std::hypot(i * Terrain::kCell - terrain.half_size() - middle.x,
                         j * Terrain::kCell - terrain.half_size() - middle.z);
          const float share = std::clamp(1.0f - away / reach, 0.0f, 1.0f);
          float& corner = left[j * across + i];
          corner = std::min(
              corner, std::lerp(1.0f, kDark, std::min(1.6f * share, 1.0f)));
        }
      }
    }
  }
  return left;
}

}  // namespace

float AloftAt(float height) {
  // In meters. A tower's top and the longest zoom stay below the first.
  constexpr float kFrom = 14.0f;
  constexpr float kFull = 55.0f;
  const float t = std::clamp((height - kFrom) / (kFull - kFrom), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

Atmosphere AirAloft(Atmosphere atmosphere, float aloft) {
  atmosphere.fog_near *= 1.0f + 1.7f * aloft;
  atmosphere.fog_far *= 1.0f + 4.0f * aloft;
  atmosphere.haze *= 1.0f - 0.75f * aloft;
  return atmosphere;
}

FarLand::FarLand(const Terrain& terrain, const Soil& soil,
                 const std::vector<Chunk>& chunks, Shader shader) {
  const int across = (terrain.cells() + kChunkCells - 1) / kChunkCells;
  const float half = terrain.half_size();
  const std::vector<float> shade = ShadeUnder(terrain, chunks);
  for (int top = 0; top < across; top += kChunks) {
    for (int left = 0; left < across; left += kChunks) {
      SharedMesh mesh;
      Sector sector;
      std::map<std::pair<int, int>, int> corners;
      const auto finish = [&] {
        if (mesh.empty()) {
          return;
        }
        const Mesh uploaded = mesh.Upload();
        const BoundingBox box = GetMeshBoundingBox(uploaded);
        sector.box = sector.models.empty()
                         ? box
                         : BoundingBox{Vector3Min(sector.box.min, box.min),
                                       Vector3Max(sector.box.max, box.max)};
        sector.models.push_back(LoadModelFromMesh(uploaded));
        sector.models.back().materials[0].shader = shader;
        FreeCopies(&sector.models.back().meshes[0]);
        mesh = SharedMesh();
        corners.clear();
      };
      const auto corner = [&](int i, int j) {
        const auto [found, added] = corners.try_emplace({i, j}, 0);
        if (added) {
          found->second =
              mesh.Add({i * Terrain::kCell - half, terrain.Corner(i, j),
                        j * Terrain::kCell - half},
                       soil.CornerUp(i, j),
                       Shade(soil.CornerColor(i, j),
                             shade[j * (terrain.cells() + 1) + i]));
        }
        return found->second;
      };
      for (int c = 0; c < kChunks * kChunks; ++c) {
        const int i = left + c % kChunks;
        const int j = top + c / kChunks;
        if (i >= across || j >= across) {
          continue;
        }
        const int nth = j * across + i;
        const Chunk& chunk = chunks[nth];
        if (chunk.built) {
          continue;
        }
        sector.chunks.push_back(nth);
        const int last_i = std::min((i + 1) * kChunkCells, terrain.cells());
        const int last_j = std::min((j + 1) * kChunkCells, terrain.cells());
        for (int z = j * kChunkCells; z < last_j; z += kStep) {
          for (int x = i * kChunkCells; x < last_i; x += kStep) {
            const int right = std::min(x + kStep, last_i);
            const int down = std::min(z + kStep, last_j);
            if (std::max({terrain.Corner(x, z), terrain.Corner(right, z),
                          terrain.Corner(x, down),
                          terrain.Corner(right, down)}) < kDeepest) {
              continue;
            }
            mesh.Face(corner(x, z), corner(right, down), corner(right, z));
            mesh.Face(corner(x, z), corner(x, down), corner(right, down));
          }
        }
        for (const Chunk::Sketch& sketch : chunk.sketches) {
          AddSmooth(mesh, sketch.faces);
          if (sketch.girth > 0.0f) {
            AddTrunk(mesh, sketch);
          }
          if (mesh.corners() > kFull) {
            finish();
          }
        }
      }
      finish();
      if (!sector.chunks.empty()) {
        sectors_.push_back(std::move(sector));
      }
    }
  }
}

// UnloadModel leaves the shader alone.
FarLand::~FarLand() {
  for (const Sector& sector : sectors_) {
    for (const Model& model : sector.models) {
      UnloadModel(model);
    }
  }
}

}  // namespace nanommo
