#include "client/scenery/ground_map.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <meshoptimizer.h>
#include <raymath.h>
#include <rlgl.h>

#include "client/render/triangles.h"
#include "client/scenery/shapes.h"
#include "common/terrain/noise.h"
#include "common/terrain/tiles.h"

namespace nanommo {

namespace {

constexpr int kSpots = 512;
constexpr std::array<float, 3> kWindow = {1.0f, 0.5f, 0.17f};

// Row by row and then column by column, over 2 * reach + 1 spots.
void Blur(std::vector<float>& values, int across, int reach) {
  const int down = static_cast<int>(values.size()) / across;
  std::vector<float> line(std::max(across, down));
  const auto pass = [&](int first, int step, int count) {
    float sum = 0.0f;
    const auto at = [&](int i) {
      return values[first + std::clamp(i, 0, count - 1) * step];
    };
    for (int i = -reach; i <= reach; ++i) {
      sum += at(i);
    }
    for (int i = 0; i < count; ++i) {
      line[i] = sum / static_cast<float>(2 * reach + 1);
      sum += at(i + reach + 1) - at(i - reach);
    }
    for (int i = 0; i < count; ++i) {
      values[first + i * step] = line[i];
    }
  };
  for (int k = 0; k < down; ++k) {
    pass(k * across, 1, across);
  }
  for (int k = 0; k < across; ++k) {
    pass(k, across, down);
  }
}

template <typename Visit>
void EachFace(const Mesh& mesh, Visit visit) {
  const auto corner = [&](int k) {
    return mesh.indices != nullptr ? static_cast<int>(mesh.indices[k]) : k;
  };
  const auto at = [&](int k) {
    return Vector3{mesh.vertices[3 * k], mesh.vertices[3 * k + 1],
                   mesh.vertices[3 * k + 2]};
  };
  for (int i = 0; i < mesh.triangleCount; ++i) {
    const int first = corner(3 * i);
    visit(at(first), at(corner(3 * i + 1)), at(corner(3 * i + 2)), first);
  }
}

}  // namespace

std::vector<GroundSpot> SpotsOf(const Terrain& terrain,
                                std::span<const Mesh> meshes, int across,
                                const Borderland& borderland) {
  const Place from = terrain.corner();
  const float spot = 2.0f * terrain.half_size() / static_cast<float>(across);
  const auto middle = [&](int i, int j) {
    return Place{.x = from.x + (static_cast<float>(i) + 0.5f) * spot,
                 .z = from.z + (static_cast<float>(j) + 0.5f) * spot};
  };
  const auto spots_in = [spot](float meters) {
    return std::max(1, static_cast<int>(std::lround(meters / spot)));
  };
  constexpr float kRound = 7.0f;
  std::vector<GroundSpot> spots(across * across);
  // With rows past the seams, for both tiles to have the same round ground.
  const TileJoin& join = terrain.shape().join;
  const int past = join.empty() ? 0 : 2 * spots_in(kRound);
  const int kept = past * across;
  std::vector<float> round(spots.size() + 2 * kept);
  for (int j = -past; j < across + past; ++j) {
    const bool own = j >= 0 && j < across;
    for (int i = 0; i < across; ++i) {
      const int k = j * across + i;
      const auto [x, z] = middle(i, own ? j : std::clamp(j, 0, across - 1));
      float height = terrain.Height(x, z);
      if (own) {
        spots[k].height = std::max(height, Terrain::kSeaLevel);
      } else if (const auto seam = std::ranges::find(
                     join.seams, from.z + (j < 0 ? 0.0f : 1.0f) * kTileSize,
                     &Seam::z);
                 seam != join.seams.end()) {
        height =
            SeamHeight(terrain.seed() - join.land_seed, *seam, middle(i, j));
      }
      round[kept + k] = std::max(height, Terrain::kSeaLevel);
    }
  }

  // In meters. What's lower over the ground has its own shade.
  constexpr float kLowest = 0.7f;
  constexpr float kStep = 0.6f;
  std::vector<float> covered(spots.size());
  for (const Mesh& mesh : meshes) {
    EachFace(mesh, [&](Vector3 a, Vector3 b, Vector3 c, int) {
      const float longest =
          std::max({Vector3Distance(a, b), Vector3Distance(b, c),
                    Vector3Distance(c, a)});
      const int steps = std::max(1, static_cast<int>(longest / kStep));
      for (int u = 0; u <= steps; ++u) {
        for (int v = 0; u + v <= steps; ++v) {
          const float s = static_cast<float>(u) / static_cast<float>(steps);
          const float t = static_cast<float>(v) / static_cast<float>(steps);
          const Vector3 at =
              a + Vector3Scale(b - a, s) + Vector3Scale(c - a, t);
          const int i = static_cast<int>(std::floor((at.x - from.x) / spot));
          const int j = static_cast<int>(std::floor((at.z - from.z) / spot));
          if (i < 0 || i >= across || j < 0 || j >= across) {
            continue;
          }
          const int k = j * across + i;
          if (at.y - spots[k].height > kLowest) {
            covered[k] = 1.0f;
          }
        }
      }
    });
  }
  Blur(covered, across, spots_in(1.0f));
  Blur(covered, across, spots_in(1.8f));
  Blur(round, across, spots_in(kRound));
  Blur(round, across, spots_in(kRound));

  constexpr float kDeep = 2.5f;
  // Meters from a seam over which the cover comes up, since that of the
  // neighbor ends there.
  constexpr float kUncovered = 4.0f;
  const auto pools_of = [](const NoiseOrigin& origin, Place at) {
    const auto [x, z] = origin.Local(at.x, at.z);
    return 0.5f + 0.33f * Noise(origin.seed + 811, x / 3.6f, z / 3.6f) +
           0.17f * Noise(origin.seed + 812, x / 1.7f, z / 1.7f);
  };
  for (int j = 0; j < across; ++j) {
    for (int i = 0; i < across; ++i) {
      const int k = j * across + i;
      const Place at = middle(i, j);
      spots[k].covered = std::clamp(covered[k], 0.0f, 1.0f) *
                         FromSeams(terrain, at.z, kUncovered);
      spots[k].hollow =
          std::clamp((round[kept + k] - spots[k].height) / kDeep, 0.0f, 1.0f);
      float pools = pools_of(OriginOf(terrain), at);
      for (const Borderland::Neighbor& next : borderland.neighbors()) {
        const float share = borderland.Share(next, at.x, at.z);
        if (share > 0.0f) {
          pools = std::lerp(pools, pools_of(next.origin, at), share);
        }
      }
      spots[k].puddle =
          std::clamp(0.85f * pools + 0.4f * spots[k].hollow, 0.0f, 1.0f);
    }
  }
  return spots;
}

std::vector<PointLight> WindowLights(std::span<const Mesh> meshes) {
  struct Window {
    Vector3 first;
    Vector3 sum;
    Vector3 out;
    float area;
    std::array<float, 3> color;
  };
  // In meters, for the panes of one window, and in square meters.
  constexpr float kApart = 1.7f;
  constexpr float kWhole = 0.7f;
  constexpr float kLantern = 0.1f;
  constexpr float kOut = 0.9f;
  constexpr float kReach = 8.5f;
  std::vector<Window> windows;
  for (const Mesh& mesh : meshes) {
    const auto first = static_cast<std::ptrdiff_t>(windows.size());
    EachFace(mesh, [&](Vector3 a, Vector3 b, Vector3 c, int corner) {
      if (mesh.colors == nullptr || mesh.colors[4 * corner + 3] != kLamplit) {
        return;
      }
      const Vector3 crossed = Vector3CrossProduct(b - a, c - a);
      const float area = 0.5f * Vector3Length(crossed);
      if (area < 1e-4f) {
        return;
      }
      const Vector3 out = Vector3Normalize(crossed);
      const Vector3 at = Vector3Scale(a + b + c, 1.0f / 3.0f);
      const auto known = std::find_if(
          windows.begin() + first, windows.end(), [&](const Window& window) {
            return Vector3Distance(window.first, at) < kApart &&
                   Vector3DotProduct(window.out, out) > 0.5f;
          });
      if (known == windows.end()) {
        // Blue panes shine in their color.
        const unsigned char* pane = &mesh.colors[4 * corner];
        const auto cold = [pane](int channel) {
          const float share = static_cast<float>(pane[channel]) / 255.0f;
          return 0.6f * share * share;
        };
        windows.push_back({at, Vector3Scale(at, area), out, area,
                           pane[2] > pane[0]
                               ? std::array{cold(0), cold(1), cold(2)}
                               : kWindow});
      } else {
        known->sum = known->sum + Vector3Scale(at, area);
        known->area += area;
      }
    });
  }
  std::vector<PointLight> lights;
  lights.reserve(windows.size());
  for (const Window& window : windows) {
    // A lantern's pane. The renderer sets those lights at the flames.
    if (window.area < kLantern) {
      continue;
    }
    const float shine = std::min(1.0f, std::sqrt(window.area / kWhole));
    lights.push_back(
        {.at = Vector3Scale(window.sum, 1.0f / window.area) +
               Vector3Scale(window.out, kOut),
         .color = {window.color[0] * shine, window.color[1] * shine,
                   window.color[2] * shine},
         .reach = kReach});
  }
  return lights;
}

GroundMap::GroundMap(const Terrain& terrain, std::span<const Mesh> meshes,
                     const Borderland& borderland)
    : half_size_(terrain.half_size()),
      middle_{terrain.middle().x, terrain.middle().z} {
  std::vector<uint16_t> pixels;
  pixels.reserve(static_cast<std::size_t>(4) * kSpots * kSpots);
  for (const GroundSpot& spot : SpotsOf(terrain, meshes, kSpots, borderland)) {
    for (const float value :
         {spot.covered, spot.puddle, spot.height, spot.hollow}) {
      pixels.push_back(meshopt_quantizeHalf(value));
    }
  }
  texture_ = rlLoadTexture(pixels.data(), kSpots, kSpots,
                           RL_PIXELFORMAT_UNCOMPRESSED_R16G16B16A16, 1);
  for (const int filter : {RL_TEXTURE_MIN_FILTER, RL_TEXTURE_MAG_FILTER}) {
    rlTextureParameters(texture_, filter, RL_TEXTURE_FILTER_LINEAR);
  }
  for (const int wrap : {RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_T}) {
    rlTextureParameters(texture_, wrap, RL_TEXTURE_WRAP_CLAMP);
  }
}

GroundMap::~GroundMap() { rlUnloadTexture(texture_); }

void GroundMap::Bind() const {
  rlActiveTextureSlot(kSlot);
  rlEnableTexture(texture_);
  rlActiveTextureSlot(0);
}

void GroundMap::Shade(const Uniforms& shader) const {
  shader.Set("groundMap", kSlot);
  shader.Set("landHalf", half_size_);
  shader.Set("landMiddle", middle_);
}

}  // namespace nanommo
