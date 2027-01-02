#include "client/scenery/cumulus.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <raymath.h>

#include "client/render/triangles.h"
#include "client/scenery/shapes.h"

namespace nanommo {

namespace {

constexpr int kRound = 14;
constexpr int kRings = 8;

struct Corner {
  Vector3 at{};
  Vector3 normal{};
};

float TopOf(const std::vector<CloudLobe>& lobes) {
  float top = 0.0f;
  for (const CloudLobe& lobe : lobes) {
    top = std::max(top, lobe.at.y + lobe.radius);
  }
  return top;
}

// Whether one other lobe hides the whole face. Of two disks of the foot that
// cover each other, the earlier one stays.
bool Hidden(const std::array<Corner, 3>& face,
            const std::vector<CloudLobe>& lobes, std::size_t own, bool foot) {
  // Overlap that hides the seam, since the faces lie inside of their ball.
  constexpr float kSeam = 0.94f;
  for (std::size_t i = 0; i < (foot ? own : lobes.size()); ++i) {
    if (i != own && std::ranges::all_of(face, [&](const Corner& corner) {
          return Vector3Distance(corner.at, lobes[i].at) <
                 kSeam * lobes[i].radius;
        })) {
      return true;
    }
  }
  return false;
}

// Leans the normals of a lobe to those of the whole cloud, which gathers the
// shade into one mass.
Vector3 Puffed(Vector3 at, Vector3 out, float top) {
  constexpr float kWhole = 0.9f;
  constexpr float kHalfDepth = 0.32f;
  const Vector3 whole = Vector3Normalize(
      {at.x / 0.5f, (at.y - 0.4f * top) / top, at.z / kHalfDepth});
  return Vector3Normalize(Vector3Add(out, Vector3Scale(whole, kWhole)));
}

}  // namespace

std::vector<CloudLobe> CumulusLobes(uint32_t seed, float tall) {
  struct Row {
    int columns;
    /// Shares of the length and of the height.
    float aside;
    float high;
  };
  constexpr std::array<Row, 3> kRows = {
      {{10, 0.0f, 1.0f}, {7, -0.18f, 0.55f}, {8, 0.17f, 0.65f}}};
  const float lean = 0.5f + 0.36f * (Roll(seed, 0, 17) - 0.5f);
  std::vector<CloudLobe> lobes;
  uint32_t nth = 0;
  for (const Row& row : kRows) {
    for (int j = 0; j < row.columns; ++j) {
      const auto roll = [seed, nth](int die, float low, float high) {
        return std::lerp(low, high, Roll(seed + 1 + nth, die, 19));
      };
      ++nth;
      const float share =
          (static_cast<float>(j) + 0.5f + roll(0, -0.3f, 0.3f)) /
          static_cast<float>(row.columns);
      const float from_peak =
          (share - lean) / (share < lean ? lean : 1.0f - lean);
      const float hump = std::max(1.0f - from_peak * from_peak, 0.0f);
      // One tower, then two low ones.
      const float rise = j % 3 == 1 ? 1.0f : 0.6f;
      const float radius = (0.05f + 0.06f * hump) * roll(1, 0.8f, 1.25f);
      const float height =
          tall * row.high * (0.1f + 0.9f * hump) * rise * roll(2, 0.8f, 1.0f);
      CloudLobe lobe{
          .at = {0.92f * (share - 0.5f),
                 std::max(height - radius, 0.45f * radius),
                 row.aside * std::sqrt(hump) + roll(3, -0.03f, 0.03f)},
          .radius = radius};
      lobes.push_back(lobe);
      // Down to the foot, to alternate sides.
      for (int k = 1; lobe.at.y > 0.7f * lobe.radius; ++k) {
        const float side = k % 2 == 0 ? 0.3f : -0.3f;
        lobe.at.x += side * radius;
        lobe.at.y = std::max(lobe.at.y - 1.05f * radius, 0.3f * radius);
        lobe.radius = radius * std::min(1.0f + 0.12f * k, 1.5f);
        lobes.push_back(lobe);
      }
    }
  }
  // A low core, which fills the gaps between the rows.
  constexpr int kCore = 7;
  for (int k = 0; k < kCore; ++k) {
    const float share = (static_cast<float>(k) + 0.5f) / kCore;
    const float from_peak =
        (share - lean) / (share < lean ? lean : 1.0f - lean);
    const float radius = 0.05f + 0.13f * (1.0f - from_peak * from_peak);
    const float squat = std::min(0.5f * tall / radius, 0.3f);
    lobes.push_back(
        {.at = {0.8f * (share - 0.5f), (squat - 0.3f) * radius, 0.0f},
         .radius = radius});
  }
  return lobes;
}

Mesh CumulusMesh(const std::vector<CloudLobe>& lobes) {
  const float top = std::max(TopOf(lobes), 1e-3f);
  std::vector<float> positions;
  std::vector<float> normals;
  const auto add = [&](std::size_t own, const std::array<Corner, 3>& face,
                       bool foot) {
    if (Hidden(face, lobes, own, foot)) {
      return;
    }
    for (const Corner& corner : face) {
      positions.insert(positions.end(),
                       {corner.at.x, corner.at.y, corner.at.z});
      normals.insert(normals.end(),
                     {corner.normal.x, corner.normal.y, corner.normal.z});
    }
  };
  for (std::size_t i = 0; i < lobes.size(); ++i) {
    const CloudLobe& lobe = lobes[i];
    // In radians, where the foot cuts the ball, or the lowest point.
    const float from = std::asin(-std::min(lobe.at.y / lobe.radius, 1.0f));
    const int rings = std::max(
        static_cast<int>(std::ceil((PI / 2.0f - from) / PI * kRings)), 3);
    const auto corner = [&](int ring, int column) -> Corner {
      const float up =
          std::lerp(from, PI / 2.0f,
                    static_cast<float>(ring) / static_cast<float>(rings));
      const float turn = 2.0f * PI *
                         (static_cast<float>(column % kRound) +
                          0.5f * static_cast<float>(ring % 2)) /
                         kRound;
      const Vector3 out{std::cos(up) * std::cos(turn), std::sin(up),
                        std::cos(up) * std::sin(turn)};
      const Vector3 at = Vector3Add(lobe.at, Vector3Scale(out, lobe.radius));
      return {.at = at, .normal = Puffed(at, out, top)};
    };
    for (int r = 0; r < rings; ++r) {
      for (int k = 0; k < kRound; ++k) {
        const Corner a = corner(r, k);
        const Corner b = corner(r, k + 1);
        const Corner c = corner(r + 1, k);
        const Corner d = corner(r + 1, k + 1);
        if (r % 2 == 0) {
          add(i, {a, c, b}, false);
          add(i, {b, c, d}, false);
        } else {
          add(i, {a, c, d}, false);
          add(i, {a, d, b}, false);
        }
      }
    }
    if (lobe.at.y < lobe.radius) {
      constexpr Vector3 kDown{0.0f, -1.0f, 0.0f};
      const Corner middle{.at = {lobe.at.x, 0.0f, lobe.at.z}, .normal = kDown};
      for (int k = 0; k < kRound; ++k) {
        add(i,
            {middle, Corner{.at = corner(0, k).at, .normal = kDown},
             Corner{.at = corner(0, k + 1).at, .normal = kDown}},
            true);
      }
    }
  }
  Mesh mesh{};
  mesh.vertexCount = static_cast<int>(positions.size() / 3);
  mesh.triangleCount = mesh.vertexCount / 3;
  mesh.vertices = MeshArray(positions);
  mesh.normals = MeshArray(normals);
  UploadMesh(&mesh, false);
  FreeCopies(&mesh);
  return mesh;
}

std::vector<CloudLobe> CumulusShade(const std::vector<CloudLobe>& lobes,
                                    int count) {
  std::vector<CloudLobe> disks;
  const float wide = 1.0f / static_cast<float>(count);
  for (int k = 0; k < count; ++k) {
    const float x = (static_cast<float>(k) + 0.5f) * wide - 0.5f;
    CloudLobe disk{.at = {x, 0.0f, 0.0f}};
    float high = 0.0f;
    for (const CloudLobe& lobe : lobes) {
      if (std::abs(lobe.at.x - x) < 0.5f * wide + 0.5f * lobe.radius) {
        disk.radius = std::max(disk.radius, std::abs(lobe.at.z) + lobe.radius);
        high = std::max(high, lobe.at.y);
      }
    }
    disk.at.y = 0.5f * high;
    if (disk.radius > 0.0f) {
      disks.push_back(disk);
    }
  }
  return disks;
}

}  // namespace nanommo
