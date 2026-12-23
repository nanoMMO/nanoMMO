#include "client/scenery/blight.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kPitch = kBlightPitch;
constexpr float kStep = kBlightStep;
constexpr int kHalfSide = Blight::kSide / 2;

// Texture units of the maps. grass.vert has 0 to 4 for its own.
constexpr std::array<int, Blight::kMaps> kMapSlots = {6, 7};

struct Level {
  int pitches;
  float least;
  float often;
};
// Least strength of a stray cell, and the share of the squares with one.
constexpr float kStrays = -0.35f;
constexpr float kStray = 0.05f;
constexpr std::array<Level, 3> kLevels = {
    {{4, 0.4f, 0.35f}, {2, 0.18f, 0.75f}, {1, 0.0f, 0.9f}}};

float Roll(uint32_t seed, int i, int j, int die) {
  return static_cast<float>(Hash(seed + 8191u * die, i, j) & 0xffffff) /
         16777216.0f;
}

// Lowest and highest ground in a square.
std::pair<float, float> Ground(const Terrain& terrain, float x, float z,
                               float half) {
  float low = terrain.Height(x, z);
  float high = low;
  for (const float dx : {-half, half}) {
    for (const float dz : {-half, half}) {
      const float height = terrain.Height(x + dx, z + dz);
      low = std::min(low, height);
      high = std::max(high, height);
    }
  }
  return {low, high};
}

}  // namespace

std::vector<Cuboid> Overrun(const Terrain& terrain, const Blighted& patch,
                            const GroundColors& colors) {
  std::vector<Cuboid> cells;
  constexpr int kWide = Blight::kSide;
  // The map's low corner, on the largest cells' grid.
  const float size = 4.0f * kPitch;
  const int left = 4 * static_cast<int>(std::floor(patch.x / size)) - kWide / 2;
  const int top = 4 * static_cast<int>(std::floor(patch.z / size)) - kWide / 2;
  std::vector<bool> taken(kWide * kWide);
  // Height of the cell on each square of the grid, for the hairlines.
  std::vector<float> tops(kWide * kWide, -1e3f);
  for (const Level& level : kLevels) {
    const float half = 0.5f * static_cast<float>(level.pitches) * kPitch;
    for (int j = 0; j < kWide; j += level.pitches) {
      for (int i = 0; i < kWide; i += level.pitches) {
        const int at_i = left + i;
        const int at_j = top + j;
        const auto roll = [&](int die) {
          return Roll(patch.id + level.pitches, at_i, at_j, die);
        };
        const float x = static_cast<float>(at_i) * kPitch + half;
        const float z = static_cast<float>(at_j) * kPitch + half;
        const float strength = StrengthAt(patch, x, z);
        // Single cells lie loose in the grass round the patch.
        const bool stray = level.pitches == 1 && strength > kStrays &&
                           strength < 0.0f && roll(0) < kStray;
        // Groups a meter wide stand higher where the patch is oldest, in cells
        // of different heights.
        const auto group = [&](int die) {
          return Roll(patch.id + 5, static_cast<int>(std::floor(x / size)),
                      static_cast<int>(std::floor(z / size)), die);
        };
        const bool tall = group(1) < 1.7f * (strength - 0.38f);
        if (taken[j * kWide + i] || (tall && level.pitches == 4) ||
            (!stray && (strength < level.least || roll(0) > level.often))) {
          continue;
        }
        for (int dj = 0; dj < level.pitches; ++dj) {
          for (int di = 0; di < level.pitches; ++di) {
            taken[(j + dj) * kWide + i + di] = true;
          }
        }
        const auto [low, high] = Ground(terrain, x, z, half);
        const float height = roll(1);
        // Steps over the ground, more than a row sinks by.
        int raised = 2 + static_cast<int>(3.0f * height);
        if (tall) {
          raised += static_cast<int>((5.0f + 12.0f * group(2)) *
                                     (0.4f + 0.6f * height));
        } else if (strength > 0.1f && group(1) > 0.8f) {
          raised += 2;
        }
        const float over =
            (std::ceil((high + 0.01f) / kStep) + static_cast<float>(raised)) *
            kStep;
        const float under = low - 0.1f;
        Cuboid cell{
            .middle = {x, 0.5f * (over + under), z},
            .half = {half, 0.5f * (over - under), half},
            .axis = 1,
            .side = 1.0f,
            .color = colors(x, z),
            .pitch = 2.0f * kStep,
            .rise = over - low + 0.05f,
            .dice = roll(2),
            .from = std::min(CoveredFrom(strength) + 0.12f * roll(3), 0.98f)};
        const float border = 1.0f - std::clamp(strength / 0.4f, 0.0f, 1.0f);
        const float which = roll(4);
        if (level.pitches <= 2 && !stray && which < 0.45f * border) {
          Cuboid hole = cell;
          hole.half.y = 0.5f * (high + 0.02f - under);
          hole.middle.y = under + hole.half.y;
          cells.push_back(hole);
          Cuboid plate = cell;
          plate.kind = level.pitches == 1 && which < 0.1f * border
                           ? Cuboid::Kind::kBare
                           : Cuboid::Kind::kCut;
          const float lifted = high + (roll(5) < 0.5f ? 3.0f : 6.0f) * kStep;
          plate.half.y = 0.035f;
          plate.middle = {x + 0.4f * kPitch, lifted, z + 0.4f * kPitch};
          cells.push_back(plate);
          continue;
        }
        for (int dj = 0; dj < level.pitches; ++dj) {
          for (int di = 0; di < level.pitches; ++di) {
            tops[(j + dj) * kWide + i + di] = over;
          }
        }
        cells.push_back(cell);
        if (level.pitches >= 2 && roll(6) < 0.04f) {
          Cuboid frame = cell;
          frame.kind = Cuboid::Kind::kFrame;
          frame.edges = 15;
          frame.middle.x += 0.45f * kPitch;
          frame.middle.z += 0.45f * kPitch;
          frame.middle.y += 0.02f;
          cells.push_back(frame);
        }
      }
    }
  }
  // Hairlines where some of the groups stand over what's next to them.
  for (Cuboid& cell : cells) {
    if (cell.kind != Cuboid::Kind::kBlack ||
        Roll(patch.id + 19, static_cast<int>(std::floor(cell.middle.x / size)),
             static_cast<int>(std::floor(cell.middle.z / size)), 1) > 0.3f) {
      continue;
    }
    const auto top_at = [&](float x, float z) {
      const int i = static_cast<int>(std::floor(x / kPitch)) - left;
      const int j = static_cast<int>(std::floor(z / kPitch)) - top;
      return i < 0 || j < 0 || i >= kWide || j >= kWide ? -1e3f
                                                        : tops[j * kWide + i];
    };
    const float over = cell.middle.y + cell.half.y;
    const float past = cell.half.x + 0.5f * kPitch;
    for (const auto& [x, z, edge] : {std::tuple{past, 0.0f, Cuboid::kTop},
                                     std::tuple{-past, 0.0f, Cuboid::kBottom},
                                     std::tuple{0.0f, past, Cuboid::kRight},
                                     std::tuple{0.0f, -past, Cuboid::kLeft}}) {
      const float next = top_at(cell.middle.x + x, cell.middle.z + z);
      if (next > -1e2f && over - next > 4.5f * kStep) {
        cell.edges |= edge;
      }
    }
  }
  return cells;
}

Mesh FogOver(const Terrain& terrain, const Blighted& patch) {
  constexpr int kSlats = 15;
  constexpr float kHighest = 1.05f;
  constexpr float kOut = 0.62f;
  Mesh mesh{};
  mesh.vertexCount = 6 * kSlats;
  mesh.triangleCount = 2 * kSlats;
  const auto floats = [&mesh](int each) {
    return static_cast<float*>(MemAlloc(static_cast<unsigned int>(
        static_cast<std::size_t>(mesh.vertexCount * each) * sizeof(float))));
  };
  mesh.vertices = floats(3);
  mesh.texcoords = floats(2);
  mesh.texcoords2 = floats(2);
  mesh.normals = floats(3);
  int vertex = 0;
  for (int slat = 0; slat < kSlats; ++slat) {
    const auto roll = [&](int die) {
      return Roll(patch.id + 53, slat, 7, die);
    };
    const float turn = 2.0f * PI * roll(0);
    const float out = kOut * patch.radius * std::sqrt(roll(1));
    const float x = patch.x + out * std::cos(turn);
    const float z = patch.z + out * std::sin(turn);
    const float wide = kPitch * std::round(4.0f + 7.0f * roll(2));
    const float high = 0.5f * kPitch * (roll(3) < 0.35f ? 1.0f : 0.5f);
    // In layers, with gaps between them.
    const float up =
        0.2f + (kHighest - 0.2f) * std::floor(5.0f * roll(4)) / 4.0f;
    const float y = terrain.Height(x, z) + up;
    for (const auto& [u, v] : {std::pair{-1.0f, -1.0f}, std::pair{1.0f, -1.0f},
                               std::pair{1.0f, 1.0f}, std::pair{-1.0f, -1.0f},
                               std::pair{1.0f, 1.0f}, std::pair{-1.0f, 1.0f}}) {
      std::ranges::copy(std::array{x, y, z}, mesh.vertices + 3 * vertex);
      std::ranges::copy(std::array{u * wide, v * high},
                        mesh.texcoords + 2 * vertex);
      std::ranges::copy(std::array{wide, high}, mesh.texcoords2 + 2 * vertex);
      std::ranges::copy(std::array{roll(5), 0.3f + 0.5f * roll(6), 0.0f},
                        mesh.normals + 3 * vertex);
      ++vertex;
    }
  }
  UploadMesh(&mesh, false);
  return mesh;
}

Blight::~Blight() { Forget(); }

void Blight::Unload(Patch& patch) {
  UnloadMesh(patch.mesh);
  if (patch.fog.vertexCount > 0) {
    UnloadMesh(patch.fog);
  }
  rlUnloadTexture(patch.map);
}

void Blight::Forget() {
  for (auto& [id, patch] : patches_) {
    Unload(patch);
  }
  patches_.clear();
}

void Blight::Update(float seconds, const Terrain& terrain,
                    std::span<const Blighted> patches,
                    const GroundColors& colors) {
  std::erase_if(patches_, [&](auto& entry) {
    if (std::ranges::contains(patches, entry.first, &Blighted::id)) {
      return false;
    }
    Unload(entry.second);
    return true;
  });
  for (const Blighted& given : patches) {
    auto [found, added] = patches_.try_emplace(given.id);
    Patch& patch = found->second;
    patch.at = given;
    if (!added) {
      // About the second between two updates of the server.
      patch.grown +=
          (given.grown - patch.grown) * (1.0f - std::exp(-2.5f * seconds));
      continue;
    }
    patch.grown = given.grown;
    const std::vector<Cuboid> cells = Overrun(terrain, given, colors);
    patch.mesh = MeshOf(cells);
    patch.box = GetMeshBoundingBox(patch.mesh);
    if (given.fog) {
      patch.fog = FogOver(terrain, given);
      patch.box.max.y += 1.5f;
    }
    std::vector<uint8_t> map(4 * kSide * kSide, 255);
    const float size = 4.0f * kPitch;
    const float left = (std::floor(given.x / size) * 4 - kHalfSide) * kPitch;
    const float top = (std::floor(given.z / size) * 4 - kHalfSide) * kPitch;
    for (int j = 0; j < kSide; ++j) {
      for (int i = 0; i < kSide; ++i) {
        const float strength =
            StrengthAt(given, left + (static_cast<float>(i) + 0.5f) * kPitch,
                       top + (static_cast<float>(j) + 0.5f) * kPitch);
        if (strength > -0.05f) {
          // Cut at a few heights, one per square.
          const float cut =
              0.15f + 0.2f * std::floor(3.0f * Roll(given.id, i, j, 9));
          map[4 * (j * kSide + i)] = static_cast<uint8_t>(255.0f * cut);
          map[4 * (j * kSide + i) + 1] =
              static_cast<uint8_t>(255.0f * CoveredFrom(strength));
        }
      }
    }
    for (const Cuboid& cell : cells) {
      if (cell.kind != Cuboid::Kind::kBlack) {
        continue;
      }
      const auto from = [](float at, float low) {
        return static_cast<int>(std::lround((at - low) / kPitch));
      };
      for (int j = from(cell.middle.z - cell.half.z, top);
           j < from(cell.middle.z + cell.half.z, top); ++j) {
        for (int i = from(cell.middle.x - cell.half.x, left);
             i < from(cell.middle.x + cell.half.x, left); ++i) {
          map[4 * (j * kSide + i)] = 0;
          map[4 * (j * kSide + i) + 1] =
              static_cast<uint8_t>(255.0f * cell.from);
        }
      }
    }
    patch.map = rlLoadTexture(map.data(), kSide, kSide,
                              RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
    rlTextureParameters(patch.map, RL_TEXTURE_MIN_FILTER,
                        RL_TEXTURE_FILTER_NEAREST);
    rlTextureParameters(patch.map, RL_TEXTURE_MAG_FILTER,
                        RL_TEXTURE_FILTER_NEAREST);
  }
}

bool Blight::Covers(float x, float z) const {
  return std::ranges::any_of(patches_, [x, z](const auto& entry) {
    Blighted at = entry.second.at;
    at.grown = entry.second.grown;
    return nanommo::Covers(at, x, z);
  });
}

int Blight::Draw(Shader shader,
                 const std::function<bool(const BoundingBox&)>& shown) const {
  int triangles = 0;
  if (patches_.empty()) {
    return triangles;
  }
  Material material = LoadMaterialDefault();
  material.shader = shader;
  const int grown = GetShaderLocation(shader, "grown");
  const int phase = GetShaderLocation(shader, "phase");
  for (const auto& [id, patch] : patches_) {
    if (patch.grown > 0.0f && shown(patch.box)) {
      SetShaderValue(shader, grown, &patch.grown, SHADER_UNIFORM_FLOAT);
      const float own = Roll(id, 1, 2, 3);
      SetShaderValue(shader, phase, &own, SHADER_UNIFORM_FLOAT);
      DrawMesh(patch.mesh, material, MatrixIdentity());
      triangles += patch.mesh.triangleCount;
    }
  }
  MemFree(material.maps);
  return triangles;
}

int Blight::DrawFog(
    Shader shader, const std::function<bool(const BoundingBox&)>& shown) const {
  int draws = 0;
  for (const auto& [id, patch] : patches_) {
    if (patch.fog.vertexCount == 0 || patch.grown <= 0.0f ||
        !shown(patch.box)) {
      continue;
    }
    SetShaderValue(shader, GetShaderLocation(shader, "grown"), &patch.grown,
                   SHADER_UNIFORM_FLOAT);
    Material material = LoadMaterialDefault();
    material.shader = shader;
    rlDisableBackfaceCulling();
    DrawMesh(patch.fog, material, MatrixIdentity());
    rlEnableBackfaceCulling();
    MemFree(material.maps);
    ++draws;
  }
  return draws;
}

void Blight::Shade(Shader shader) const {
  std::array<Vector4, kMaps> places{};
  int nth = 0;
  for (const auto& [id, patch] : patches_) {
    if (nth == kMaps) {
      break;
    }
    const float size = 4.0f * kPitch;
    places[nth] = {(std::floor(patch.at.x / size) * 4 - kHalfSide) * kPitch,
                   (std::floor(patch.at.z / size) * 4 - kHalfSide) * kPitch,
                   1.0f / kPitch, patch.grown};
    rlActiveTextureSlot(kMapSlots[nth]);
    rlEnableTexture(patch.map);
    ++nth;
  }
  rlActiveTextureSlot(0);
  SetShaderValueV(shader, GetShaderLocation(shader, "cutPlaces"), places.data(),
                  SHADER_UNIFORM_VEC4, kMaps);
  for (int k = 0; k < kMaps; ++k) {
    const std::string name = "cutMap" + std::to_string(k);
    SetShaderValue(shader, GetShaderLocation(shader, name.c_str()),
                   &kMapSlots[k], SHADER_UNIFORM_INT);
  }
}

}  // namespace nanommo
