#include "client/scenery/blight.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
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

// Texture unit of the maps. grass.vert has 0 to 4 for its own.
constexpr int kMapUnit = 6;
constexpr int kMapFormat = RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;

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

// The low corner of a patch's map on the grid of the land, at a multiple of the
// largest cells.
struct Corner {
  int i;
  int j;
};

Corner CornerOf(const Blighted& patch) {
  constexpr float kLargest = 4.0f * kPitch;
  return {4 * static_cast<int>(std::floor(patch.x / kLargest)) - kHalfSide,
          4 * static_cast<int>(std::floor(patch.z / kLargest)) - kHalfSide};
}

// Share of the squares of a meter that are one block.
constexpr float kWholeBlocks = 0.75f;

// Radius under which a patch is a single level.
constexpr float kFlat = 2.5f;

// Steps of a cell over the ground, the most where the patch is oldest.
int Raised(const Blighted& patch, float strength, int pitches, float roll) {
  if (patch.radius < kFlat) {
    return 1;
  }
  const float old = std::clamp((strength - 0.15f) / 0.6f, 0.0f, 1.0f);
  if (pitches == 4 && old > 0.3f && roll > 0.72f) {
    return 4 +
           static_cast<int>(std::lround(3.0f * old * (roll - 0.72f) / 0.28f));
  }
  return 1 + static_cast<int>(2.6f * old * roll + 0.4f);
}

// Cubes that hang over the patch, smaller toward the top.
void AddLoose(const Terrain& terrain, const Blighted& patch,
              std::vector<Cuboid>& cells) {
  const int loose = static_cast<int>(std::lround(2.4f * patch.radius));
  constexpr float kHighest = 2.2f;
  for (int n = 0, tried = 0; n < loose && tried < 20 * loose; ++tried) {
    const auto roll = [&](int die) {
      return Roll(patch.id + 53, tried, 7, die);
    };
    const float half = roll(0) < 0.4f ? 0.5f * kPitch : 0.25f * kPitch;
    const auto on_grid = [half](float at) {
      return (2.0f * std::floor(at / (2.0f * half)) + 1.0f) * half;
    };
    const float x = on_grid(patch.x + patch.radius * (2.0f * roll(1) - 1.0f));
    const float z = on_grid(patch.z + patch.radius * (2.0f * roll(2) - 1.0f));
    if (StrengthAt(patch, x, z) < 0.12f) {
      continue;
    }
    const float up = std::lerp(0.7f, kHighest, roll(3) * roll(4));
    const float y = on_grid(terrain.Height(x, z) + up);
    cells.push_back({.middle = {x, y, z},
                     .half = {half, half, half},
                     .axis = 1,
                     .side = 1.0f,
                     .pitch = kStep,
                     .rise = up,
                     .dice = roll(5),
                     .from = 0.5f + 0.4f * roll(6),
                     .edges = 15,
                     .whole = true,
                     .loose = true});
    ++n;
  }
}

}  // namespace

std::vector<Cuboid> Overrun(const Terrain& terrain, const Blighted& patch) {
  constexpr int kWide = Blight::kSide;
  const Corner corner = CornerOf(patch);
  const auto middle_of = [&corner](int i, int j, int pitches) {
    const float half = 0.5f * static_cast<float>(pitches);
    return Vector2{(static_cast<float>(corner.i + i) + half) * kPitch,
                   (static_cast<float>(corner.j + j) + half) * kPitch};
  };
  Blighted whole = patch;
  whole.grown = 1.0f;
  std::vector<bool> open(kWide * kWide);
  for (int j = 0; j < kWide; ++j) {
    for (int i = 0; i < kWide; ++i) {
      const Vector2 at = middle_of(i, j, 1);
      open[j * kWide + i] = Covers(whole, at.x, at.y);
    }
  }
  std::vector<Cuboid> cells;
  // Height of the cell on a square.
  std::vector<float> tops(kWide * kWide, -1e3f);
  for (const int pitches : {4, 2, 1}) {
    const float half = 0.5f * static_cast<float>(pitches) * kPitch;
    for (int j = 0; j < kWide; j += pitches) {
      for (int i = 0; i < kWide; i += pitches) {
        const auto squares = [&](const auto& visit) {
          for (int dj = 0; dj < pitches; ++dj) {
            for (int di = 0; di < pitches; ++di) {
              visit((j + dj) * kWide + i + di);
            }
          }
        };
        bool covered = true;
        squares([&](int square) { covered = covered && open[square]; });
        const auto roll = [&](int die) {
          return Roll(patch.id + pitches, corner.i + i, corner.j + j, die);
        };
        if (!covered || (pitches == 4 && roll(0) > kWholeBlocks)) {
          continue;
        }
        const auto [x, z] = middle_of(i, j, pitches);
        const float strength = StrengthAt(patch, x, z);
        const auto [low, high] = Ground(terrain, x, z, half);
        const float over =
            (std::ceil((high + 0.01f) / kStep) +
             static_cast<float>(Raised(patch, strength, pitches, roll(1)))) *
            kStep;
        const float under = low - 0.1f;
        squares([&](int square) {
          open[square] = false;
          tops[square] = over;
        });
        cells.push_back(
            {.middle = {x, 0.5f * (over + under), z},
             .half = {half, 0.5f * (over - under), half},
             .axis = 1,
             .side = 1.0f,
             .pitch = kStep,
             .rise = over - low + 0.05f,
             .dice = roll(2),
             .from = std::min(CoveredFrom(strength) + 0.12f * roll(3), 0.98f)});
      }
    }
  }
  const auto top_at = [&](float x, float z) {
    const int i = static_cast<int>(std::floor(x / kPitch)) - corner.i;
    const int j = static_cast<int>(std::floor(z / kPitch)) - corner.j;
    return i < 0 || j < 0 || i >= kWide || j >= kWide ? -1e3f
                                                      : tops[j * kWide + i];
  };
  // Lines where most of an edge is over what's next to it.
  for (Cuboid& cell : cells) {
    const float over = cell.middle.y + cell.half.y - 0.5f * kStep;
    const int pitches =
        static_cast<int>(std::lround(2.0f * cell.half.x / kPitch));
    for (const auto& [dx, dz, edge] :
         {std::tuple{1.0f, 0.0f, Cuboid::kTop},
          std::tuple{-1.0f, 0.0f, Cuboid::kBottom},
          std::tuple{0.0f, 1.0f, Cuboid::kRight},
          std::tuple{0.0f, -1.0f, Cuboid::kLeft}}) {
      int lower = 0;
      for (int k = 0; k < pitches; ++k) {
        const float along =
            (static_cast<float>(k) + 0.5f) * kPitch - cell.half.x;
        const float past = cell.half.x + 0.5f * kPitch;
        lower += top_at(cell.middle.x + dx * past + dz * along,
                        cell.middle.z + dz * past + dx * along) < over
                     ? 1
                     : 0;
      }
      if (2 * lower > pitches) {
        cell.edges |= edge;
      }
    }
  }
  if (patch.fog) {
    AddLoose(terrain, patch, cells);
  }
  return cells;
}

std::vector<uint8_t> GrassLeft(const Blighted& patch) {
  constexpr int kWide = Blight::kSide;
  const Corner corner = CornerOf(patch);
  Blighted whole = patch;
  whole.grown = 1.0f;
  std::vector<uint8_t> map(4 * kWide * kWide, 255);
  // Squares past the outline where the grass is cut, with the height left.
  constexpr std::array<float, 4> kLeft = {0.0f, 0.12f, 0.12f, 0.3f};
  constexpr int kMargin = static_cast<int>(kLeft.size()) - 1;
  const auto channel = [](float share) {
    return static_cast<uint8_t>(255.0f * std::clamp(share, 0.0f, 1.0f));
  };
  for (int j = 0; j < kWide; ++j) {
    for (int i = 0; i < kWide; ++i) {
      const float x = (static_cast<float>(corner.i + i) + 0.5f) * kPitch;
      const float z = (static_cast<float>(corner.j + j) + 0.5f) * kPitch;
      if (!Covers(whole, x, z)) {
        continue;
      }
      const float from = CoveredFrom(StrengthAt(patch, x, z));
      for (int dj = -kMargin; dj <= kMargin; ++dj) {
        for (int di = -kMargin; di <= kMargin; ++di) {
          if (i + di < 0 || j + dj < 0 || i + di >= kWide || j + dj >= kWide) {
            continue;
          }
          const auto away =
              static_cast<std::size_t>(std::max(std::abs(di), std::abs(dj)));
          uint8_t* square = &map[4 * ((j + dj) * kWide + i + di)];
          square[0] = std::min(square[0], channel(kLeft[away]));
          square[1] = std::min(square[1], channel(from));
        }
      }
    }
  }
  return map;
}

Blight::~Blight() { Forget(); }

void Blight::Unload(Patch& patch) { UnloadMesh(patch.mesh); }

void Blight::Forget() {
  for (auto& [id, patch] : patches_) {
    Unload(patch);
  }
  patches_.clear();
  if (maps_ != 0) {
    rlUnloadTexture(maps_);
    maps_ = 0;
  }
}

void Blight::Update(float seconds, const Terrain& terrain,
                    std::span<const Blighted> patches) {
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
    patch.mesh = MeshOf(Overrun(terrain, given));
    patch.box = GetMeshBoundingBox(patch.mesh);
    patch.box.max.y += 2.0f * kStep;
    patch.map = FreeMap();
    if (patch.map < kMaps) {
      const std::vector<uint8_t> map = GrassLeft(given);
      rlUpdateTexture(maps_, 0, patch.map * kSide, kSide, kSide, kMapFormat,
                      map.data());
    }
  }
}

int Blight::FreeMap() {
  if (maps_ == 0) {
    maps_ = rlLoadTexture(nullptr, kSide, kMaps * kSide, kMapFormat, 1);
    for (const int filter : {RL_TEXTURE_MIN_FILTER, RL_TEXTURE_MAG_FILTER}) {
      rlTextureParameters(maps_, filter, RL_TEXTURE_FILTER_NEAREST);
    }
  }
  int map = 0;
  while (std::ranges::any_of(
      patches_, [map](const auto& entry) { return entry.second.map == map; })) {
    ++map;
  }
  return map;
}

bool Blight::Covers(float x, float z) const {
  return std::ranges::any_of(patches_, [x, z](const auto& entry) {
    Blighted at = entry.second.at;
    at.grown = entry.second.grown;
    return nanommo::Covers(at, x, z);
  });
}

MeshPass::Work Blight::Draw(
    Shader shader, const std::function<bool(const BoundingBox&)>& shown) const {
  if (patches_.empty()) {
    return {};
  }
  MeshPass pass;
  const int grown = GetShaderLocation(shader, "grown");
  const int phase = GetShaderLocation(shader, "phase");
  for (const auto& [id, patch] : patches_) {
    if (patch.grown > 0.0f && shown(patch.box)) {
      SetShaderValue(shader, grown, &patch.grown, SHADER_UNIFORM_FLOAT);
      const float own = Roll(id, 1, 2, 3);
      SetShaderValue(shader, phase, &own, SHADER_UNIFORM_FLOAT);
      pass.Draw(patch.mesh, shader);
    }
  }
  return pass.work();
}

void Blight::Shade(Shader shader) const {
  std::array<Vector4, kMaps> places{};
  int cuts = 0;
  for (const auto& [id, patch] : patches_) {
    if (patch.map >= kMaps) {
      continue;
    }
    const Corner corner = CornerOf(patch.at);
    places[patch.map] = {static_cast<float>(corner.i) * kPitch,
                         static_cast<float>(corner.j) * kPitch, 1.0f / kPitch,
                         patch.grown};
    cuts = std::max(cuts, patch.map + 1);
  }
  rlActiveTextureSlot(kMapUnit);
  rlEnableTexture(maps_);
  rlActiveTextureSlot(0);
  SetShaderValue(shader, GetShaderLocation(shader, "cuts"), &cuts,
                 SHADER_UNIFORM_INT);
  SetShaderValueV(shader, GetShaderLocation(shader, "cutPlaces"), places.data(),
                  SHADER_UNIFORM_VEC4, kMaps);
  SetShaderValue(shader, GetShaderLocation(shader, "cutMap"), &kMapUnit,
                 SHADER_UNIFORM_INT);
}

}  // namespace nanommo
