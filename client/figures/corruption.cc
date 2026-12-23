#include "client/figures/corruption.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include <raymath.h>

#include "common/terrain/noise.h"

namespace nanommo {

namespace {

struct SkinPoint {
  Vector3 at{};
  Vector3 normal{};
  Color color = WHITE;
  int bone = 0;
};

// In [0, 1).
class Dice {
 public:
  explicit Dice(uint32_t seed) : seed_(seed) {}

  float Next() {
    return static_cast<float>(Hash(seed_, ++rolled_, 41) & 0xffffff) /
           16777216.0f;
  }
  std::size_t Below(std::size_t count) {
    return std::min(
        static_cast<std::size_t>(Next() * static_cast<float>(count)),
        count - 1);
  }

 private:
  uint32_t seed_;
  int32_t rolled_ = 0;
};

// Evenly spaced over the area.
std::vector<SkinPoint> Sampled(const Mesh& mesh, float apart) {
  std::vector<SkinPoint> points;
  const auto* at = reinterpret_cast<const Vector3*>(mesh.vertices);
  const auto* normals = reinterpret_cast<const Vector3*>(mesh.normals);
  float owed = 0.5f;
  for (int t = 0; t < mesh.triangleCount; ++t) {
    std::array<int, 3> corner{};
    for (int k = 0; k < 3; ++k) {
      corner[k] = mesh.indices != nullptr ? mesh.indices[3 * t + k] : 3 * t + k;
    }
    const Vector3 a = at[corner[0]];
    const Vector3 ab = Vector3Subtract(at[corner[1]], a);
    const Vector3 ac = Vector3Subtract(at[corner[2]], a);
    owed += 0.5f * Vector3Length(Vector3CrossProduct(ab, ac)) / (apart * apart);
    for (int k = 0; owed >= 1.0f; ++k, owed -= 1.0f) {
      const auto roll = [&](int die) {
        return static_cast<float>(Hash(977, t, 2 * k + die) & 0xffff) /
               65536.0f;
      };
      float u = roll(0);
      float v = roll(1);
      if (u + v > 1.0f) {
        u = 1.0f - u;
        v = 1.0f - v;
      }
      const int nearest = u + v < 0.5f ? corner[0]
                          : u > v      ? corner[1]
                                       : corner[2];
      SkinPoint point{.at = Vector3Add(a, Vector3Add(Vector3Scale(ab, u),
                                                     Vector3Scale(ac, v))),
                      .normal = normals[nearest]};
      if (mesh.colors != nullptr) {
        const unsigned char* color = mesh.colors + 4 * nearest;
        point.color = {color[0], color[1], color[2], 255};
      }
      if (mesh.boneIndices != nullptr) {
        const float* weights = mesh.boneWeights + 4 * nearest;
        const auto most = std::max_element(weights, weights + 4) - weights;
        point.bone = mesh.boneIndices[4 * nearest + most];
      }
      points.push_back(point);
    }
  }
  return points;
}

struct Region {
  Vector3 middle;
  float radius;
};

// 1 in the middle of a region, 0 at its edge and negative outside.
float StrengthAt(const std::vector<Region>& regions, Vector3 at) {
  float strength = -10.0f;
  for (const Region& region : regions) {
    Vector3 off = Vector3Subtract(at, region.middle);
    // Keeps a region from reaching through to the other side.
    off.x *= 1.5f;
    strength = std::max(strength, 1.0f - Vector3Length(off) / region.radius);
  }
  return strength;
}

std::vector<Region> RegionsOn(std::span<const SkinPoint> points, float reach,
                              Dice& dice) {
  Vector3 low = points.front().at;
  Vector3 high = low;
  for (const SkinPoint& point : points) {
    low = Vector3Min(low, point.at);
    high = Vector3Max(high, point.at);
  }
  const float side = dice.Next() < 0.5f ? -1.0f : 1.0f;
  const float wide = std::max(high.x, -low.x);
  const auto seed = [&](float on, float from, float to, float radius) {
    std::vector<Vector3> found;
    for (const SkinPoint& point : points) {
      const float up = (point.at.y - low.y) / std::max(high.y - low.y, 1e-3f);
      if (on * point.at.x > 0.25f * wide && up >= from && up <= to) {
        found.push_back(point.at);
      }
    }
    if (found.empty()) {
      found.push_back(points[dice.Below(points.size())].at);
    }
    return Region{.middle = found[dice.Below(found.size())],
                  .radius = radius * reach};
  };
  return {seed(side, 0.6f, 0.9f, 0.24f), seed(side, 0.1f, 0.7f, 0.12f),
          seed(-side, 0.4f, 1.0f, 0.08f)};
}

// Points with the same outward axis in one square of the grid.
struct Group {
  std::vector<std::size_t> points;
  float low = 0.0f;
  float high = 0.0f;
};

std::vector<Group> Split(std::vector<std::size_t> found, float apart,
                         std::span<const SkinPoint> points, int axis) {
  const auto depth = [&](std::size_t i) { return Axis(points[i].at, axis); };
  std::ranges::sort(found, {}, depth);
  std::vector<Group> groups;
  for (const std::size_t i : found) {
    if (groups.empty() || depth(i) - groups.back().high > apart) {
      groups.push_back({.low = depth(i)});
    }
    groups.back().points.push_back(i);
    groups.back().high = depth(i);
  }
  return groups;
}

int BoneOf(const Group& group, std::span<const SkinPoint> points,
           float* share) {
  std::map<int, int> votes;
  for (const std::size_t i : group.points) {
    ++votes[points[i].bone];
  }
  const auto most = std::ranges::max_element(
      votes, {}, [](const auto& vote) { return vote.second; });
  *share = static_cast<float>(most->second) /
           static_cast<float>(group.points.size());
  return most->first;
}

Color ColorOf(const Group& group, std::span<const SkinPoint> points) {
  std::array<float, 3> sum{};
  for (const std::size_t i : group.points) {
    sum[0] += points[i].color.r;
    sum[1] += points[i].color.g;
    sum[2] += points[i].color.b;
  }
  const auto count = static_cast<float>(group.points.size());
  return {static_cast<unsigned char>(sum[0] / count),
          static_cast<unsigned char>(sum[1] / count),
          static_cast<unsigned char>(sum[2] / count), 255};
}

struct Level {
  int pitches;
  // Least strength of the region.
  float least;
  // Share of the squares that take a cell.
  float often;
};
constexpr std::array<Level, 3> kLevels = {
    {{4, 0.3f, 0.85f}, {2, 0.06f, 0.92f}, {1, -0.08f, 0.55f}}};

}  // namespace

float PitchFor(float reach) { return std::clamp(0.036f * reach, 0.02f, 0.11f); }

std::vector<Cuboid> Infest(const Mesh& mesh, float pitch, uint32_t seed) {
  constexpr float kSamples = 2.4f;
  const std::vector<SkinPoint> points = Sampled(mesh, pitch / kSamples);
  std::vector<Cuboid> cells;
  if (points.empty()) {
    return cells;
  }
  Dice dice(seed);
  Vector3 low = points.front().at;
  Vector3 high = low;
  for (const SkinPoint& point : points) {
    low = Vector3Min(low, point.at);
    high = Vector3Max(high, point.at);
  }
  const float reach = Vector3Distance(low, high) * 0.8f;
  const std::vector<Region> regions = RegionsOn(points, reach, dice);
  // Level and upright plane of the grid along which edges have a hairline.
  std::array<float, 3> planes{};
  for (int axis = 0; axis < 3; ++axis) {
    planes[axis] =
        4.0f * pitch *
        std::round(Axis(regions[axis % 2].middle, axis) / (4.0f * pitch));
  }
  const Vector3 slip = Vector3Scale({1.0f, -1.0f, 1.0f}, 0.5f * pitch);

  std::vector<bool> covered(points.size());
  for (const Level& level : kLevels) {
    const float size = static_cast<float>(level.pitches) * pitch;
    std::map<std::tuple<int, int, int, int>, std::vector<std::size_t>> squares;
    for (std::size_t i = 0; i < points.size(); ++i) {
      if (covered[i] ||
          StrengthAt(regions, points[i].at) < level.least - 0.2f) {
        continue;
      }
      const Vector3& n = points[i].normal;
      const int axis =
          std::abs(n.x) >= std::abs(n.y) && std::abs(n.x) >= std::abs(n.z) ? 0
          : std::abs(n.y) >= std::abs(n.z)                                 ? 1
                                                                           : 2;
      squares[{axis, Axis(n, axis) < 0.0f ? -1 : 1,
               static_cast<int>(
                   std::floor(Axis(points[i].at, (axis + 1) % 3) / size)),
               static_cast<int>(
                   std::floor(Axis(points[i].at, (axis + 2) % 3) / size))}]
          .push_back(i);
    }
    for (auto& [key, found] : squares) {
      const auto& [axis, side, i, j] = key;
      for (const Group& group :
           Split(std::move(found), 0.7f * size, points, axis)) {
        const float filled =
            static_cast<float>(group.points.size()) /
            (kSamples * kSamples *
             static_cast<float>(level.pitches * level.pitches));
        const float roll = dice.Next();
        float share = 0.0f;
        const int bone = BoneOf(group, points, &share);
        Vector3 middle{};
        Axis(middle, axis) = 0.5f * (group.low + group.high);
        Axis(middle, (axis + 1) % 3) = (static_cast<float>(i) + 0.5f) * size;
        Axis(middle, (axis + 2) % 3) = (static_cast<float>(j) + 0.5f) * size;
        const float strength = StrengthAt(regions, middle);
        if (filled < 0.5f || strength < level.least || roll > level.often ||
            group.high - group.low > 1.1f * size ||
            (level.pitches > 1 && share < 0.7f)) {
          continue;
        }
        for (const std::size_t p : group.points) {
          covered[p] = true;
        }
        const float step = 0.5f * pitch;
        const auto way = static_cast<float>(side);
        const float surface = side > 0 ? group.high : -group.low;
        const float under = side > 0 ? group.low : -group.high;
        const float height = dice.Next();
        const float raised = height > 0.96f   ? 4.0f
                             : height > 0.86f ? 2.0f
                             : height > 0.6f  ? 1.0f
                                              : 0.0f;
        float top = (std::ceil((surface + 0.3f * step) / step) + raised) * step;
        float foot = under - step;
        Cuboid cell{.axis = axis,
                    .side = way,
                    .color = ColorOf(group, points),
                    .bone = bone,
                    .pitch = pitch,
                    .rise = pitch,
                    .dice = dice.Next()};
        for (const int across : {(axis + 1) % 3, (axis + 2) % 3}) {
          Axis(cell.half, across) = 0.5f * size;
        }
        const auto put = [&](Cuboid placed, float from, float to) {
          Axis(placed.half, axis) = 0.5f * (to - from);
          placed.middle = middle;
          Axis(placed.middle, axis) = way * 0.5f * (from + to);
          return placed;
        };
        const float border = 1.0f - std::clamp(strength / 0.35f, 0.0f, 1.0f);
        const float which = dice.Next();
        if (which < 0.4f * border && level.pitches <= 2) {
          // Lifted off, with a black square where it was.
          cells.push_back(put(cell, foot, surface + 0.2f * step));
          Cuboid plate = put(cell, top + step, top + 1.6f * step);
          plate.kind =
              which < 0.07f * border ? Cuboid::Kind::kBare : Cuboid::Kind::kCut;
          for (const int across : {(axis + 1) % 3, (axis + 2) % 3}) {
            Axis(plate.middle, across) += Axis(slip, across);
          }
          cells.push_back(plate);
          continue;
        }
        cell = put(cell, foot, top);
        for (int k = 0; k < 2; ++k) {
          const int across = (axis + 1 + k) % 3;
          for (const float edge : {1.0f, -1.0f}) {
            const float at =
                Axis(cell.middle, across) + edge * Axis(cell.half, across);
            if (across != 0 && std::abs(at - planes[across]) < 0.1f * pitch) {
              cell.edges |=
                  static_cast<uint8_t>((edge > 0.0f ? 1 : 2) << (2 * k));
            }
          }
        }
        cells.push_back(cell);
        if (level.pitches >= 2 && dice.Next() < 0.08f) {
          Cuboid frame = put(cell, top - step, top + 0.2f * step);
          frame.kind = Cuboid::Kind::kFrame;
          frame.edges = 15;
          for (const int across : {(axis + 1) % 3, (axis + 2) % 3}) {
            Axis(frame.middle, across) += Axis(slip, across);
          }
          cells.push_back(frame);
        }
      }
    }
  }
  return cells;
}

namespace {

// Without the scale.
Matrix Turned(const Matrix& m, Vector3 from) {
  const Vector3 x = Vector3Normalize({m.m0, m.m1, m.m2});
  const Vector3 y = Vector3Normalize({m.m4, m.m5, m.m6});
  const Vector3 z = Vector3Normalize({m.m8, m.m9, m.m10});
  Matrix turned = MatrixIdentity();
  turned.m0 = x.x, turned.m1 = x.y, turned.m2 = x.z;
  turned.m4 = y.x, turned.m5 = y.y, turned.m6 = y.z;
  turned.m8 = z.x, turned.m9 = z.y, turned.m10 = z.z;
  turned.m12 = m.m12 - from.x;
  turned.m13 = m.m13 - from.y;
  turned.m14 = m.m14 - from.z;
  return turned;
}

}  // namespace

PartCells::PartCells(std::span<const RigidPart> parts, Vector3 at, float reach,
                     uint32_t seed) {
  std::vector<Vector3> corners;
  std::vector<Vector3> normals;
  std::vector<Color> colors;
  std::vector<unsigned char> bones;
  std::vector<float> weights;
  for (std::size_t part = 0; part < parts.size(); ++part) {
    inverse_.push_back(MatrixInvert(Turned(parts[part].transform, at)));
    const Mesh& mesh = *parts[part].mesh;
    const auto* own = reinterpret_cast<const Vector3*>(mesh.vertices);
    for (int t = 0; t < mesh.triangleCount; ++t) {
      std::array<Vector3, 3> corner;
      for (int k = 0; k < 3; ++k) {
        const int i =
            mesh.indices != nullptr ? mesh.indices[3 * t + k] : 3 * t + k;
        corner[k] = Vector3Subtract(
            Vector3Transform(own[i], parts[part].transform), at);
      }
      const Vector3 normal = Vector3Normalize(
          Vector3CrossProduct(Vector3Subtract(corner[1], corner[0]),
                              Vector3Subtract(corner[2], corner[0])));
      for (const Vector3& each : corner) {
        corners.push_back(each);
        normals.push_back(normal);
        colors.push_back(parts[part].color);
        bones.insert(bones.end(), {static_cast<unsigned char>(part), 0, 0, 0});
        weights.insert(weights.end(), {1.0f, 0.0f, 0.0f, 0.0f});
      }
    }
  }
  Mesh body{};
  body.vertexCount = static_cast<int>(corners.size());
  body.triangleCount = body.vertexCount / 3;
  body.vertices = &corners[0].x;
  body.normals = &normals[0].x;
  body.colors = &colors[0].r;
  body.boneIndices = bones.data();
  body.boneWeights = weights.data();
  mesh_ = MeshOf(Infest(body, PitchFor(reach), seed));
}

PartCells::~PartCells() { UnloadMesh(mesh_); }

void PartCells::Draw(Shader shader, std::span<const RigidPart> parts,
                     float dissolve, Color color) {
  moved_.clear();
  for (std::size_t part = 0; part < inverse_.size(); ++part) {
    moved_.push_back(
        part < parts.size()
            ? MatrixMultiply(inverse_[part], Turned(parts[part].transform, {}))
            : MatrixIdentity());
  }
  constexpr float kGrown = 1.0f;
  SetShaderValue(shader, GetShaderLocation(shader, "grown"), &kGrown,
                 SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "dissolve"), &dissolve,
                 SHADER_UNIFORM_FLOAT);
  Material material = LoadMaterialDefault();
  material.shader = shader;
  int first = 0;
  Model model{};
  model.transform = MatrixIdentity();
  model.meshCount = 1;
  model.meshes = &mesh_;
  model.materialCount = 1;
  model.materials = &material;
  model.meshMaterial = &first;
  model.boneMatrices = moved_.data();
  model.skeleton.boneCount = static_cast<int>(moved_.size());
  DrawModel(model, {0.0f, 0.0f, 0.0f}, 1.0f, color);
  MemFree(material.maps);
}

}  // namespace nanommo
