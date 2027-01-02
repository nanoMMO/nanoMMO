#include "client/figures/corruption.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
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
    const int due = static_cast<int>(owed);
    owed -= static_cast<float>(due);
    for (int k = 0; k < due; ++k) {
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

// Where the cells started, and how far they came.
struct Region {
  Vector3 middle;
  float radius;
};

// Sideways counts for more, which keeps a region from reaching through to the
// other side.
float Away(const Region& region, Vector3 at) {
  Vector3 off = Vector3Subtract(at, region.middle);
  off.x *= 1.6f;
  return Vector3Length(off);
}

// 1 in the middle of the region, 0 at the edge and negative outside.
float StrengthAt(const Region& region, Vector3 at) {
  // Bays in the outline.
  const float bay = 0.35f * region.radius;
  const float ragged = 0.5f * (Noise(71, (at.x + at.z) / bay, at.y / bay) +
                               Noise(72, (at.x - at.z) / bay, at.y / bay));
  return 1.0f - Away(region, at) / region.radius + 0.28f * ragged;
}

// Whether the middle of a cell of the grid is in the region.
bool Holds(const Region& region, const std::array<int, 3>& cell, float pitch) {
  return StrengthAt(region, {(static_cast<float>(cell[0]) + 0.5f) * pitch,
                             (static_cast<float>(cell[1]) + 0.5f) * pitch,
                             (static_cast<float>(cell[2]) + 0.5f) * pitch}) >
         0.0f;
}

// On one side, round a shoulder, on the head or down a leg.
Region RegionOn(std::span<const SkinPoint> points, uint32_t seed, Dice& dice) {
  Vector3 low = points.front().at;
  Vector3 high = low;
  for (const SkinPoint& point : points) {
    low = Vector3Min(low, point.at);
    high = Vector3Max(high, point.at);
  }
  const Vector3 size = Vector3Subtract(high, low);
  const auto share = [](float at, float from, float length) {
    return (at - from) / std::max(length, 1e-3f);
  };
  // On four legs, how far a point is from the tail to the head. The head is at
  // the higher end.
  const bool lengthways = size.z > 0.7f * size.y && size.z > 1.2f * size.x;
  float leans = 0.0f;
  for (const SkinPoint& point : points) {
    const float along = share(point.at.z, low.z, size.z);
    leans += (std::abs(along - 0.5f) > 0.3f ? along - 0.5f : 0.0f) *
             (share(point.at.y, low.y, size.y) - 0.5f);
  }
  const auto ahead = [&](const SkinPoint& point) {
    const float along = share(point.at.z, low.z, size.z);
    return !lengthways ? 0.0f : leans > 0.0f ? along : 1.0f - along;
  };
  struct Place {
    // Shares of the height, and of the length on four legs.
    float from;
    float to;
    float behind;
    // Share of the half width that it's off the middle.
    float aside;
    // Share of the surface.
    float covers;
  };
  constexpr std::array<Place, 3> kUpright = {
      {{0.88f, 0.97f, 0.0f, 0.05f, 0.18f},
       {0.6f, 0.8f, 0.0f, 0.4f, 0.3f},
       {0.3f, 0.45f, 0.0f, 0.35f, 0.3f}}};
  constexpr std::array<Place, 3> kOnFours = {
      {{0.6f, 0.9f, 0.82f, 0.05f, 0.13f},
       {0.5f, 0.75f, 0.55f, 0.4f, 0.3f},
       {0.25f, 0.5f, 0.0f, 0.35f, 0.28f}}};
  const std::array<Place, 3>& places = lengthways ? kOnFours : kUpright;
  const Place& place = places[seed % places.size()];
  const float side = dice.Next() < 0.5f ? -1.0f : 1.0f;
  const float wide = std::max(high.x, -low.x);
  std::vector<Vector3> found;
  for (const SkinPoint& point : points) {
    const float up = share(point.at.y, low.y, size.y);
    if (side * point.at.x > place.aside * wide && up >= place.from &&
        up <= place.to && ahead(point) >= place.behind) {
      found.push_back(point.at);
    }
  }
  Region region{.middle = found.empty() ? points[dice.Below(points.size())].at
                                        : found[dice.Below(found.size())]};
  std::vector<float> away;
  away.reserve(points.size());
  for (const SkinPoint& point : points) {
    away.push_back(Away(region, point.at));
  }
  const auto last =
      away.begin() + static_cast<std::ptrdiff_t>(
                         place.covers * static_cast<float>(away.size() - 1));
  std::ranges::nth_element(away, last);
  region.radius = std::max(*last, 1e-3f);
  return region;
}

// Points of the surface under one block.
struct Filled {
  std::vector<std::size_t> points;
};

// A square of the grid on one face of the body.
struct Place {
  int axis = 0;
  int side = 1;
  int i = 0;
  int j = 0;
  // Along the axis, for a body with several layers.
  int layer = 0;

  auto operator<=>(const Place&) const = default;
};

// The bone of most of the points.
int BoneOf(const Filled& cell, std::span<const SkinPoint> points) {
  std::map<int, int> votes;
  for (const std::size_t i : cell.points) {
    ++votes[points[i].bone];
  }
  return std::ranges::max_element(votes, {},
                                  [](const auto& vote) { return vote.second; })
      ->first;
}

// Outward axis of a normal, and the sign.
std::pair<int, int> Outward(const Vector3& n) {
  const int axis =
      std::abs(n.x) >= std::abs(n.y) && std::abs(n.x) >= std::abs(n.z) ? 0
      : std::abs(n.y) >= std::abs(n.z)                                 ? 1
                                                                       : 2;
  return {axis, Axis(n, axis) < 0.0f ? -1 : 1};
}

}  // namespace

float PitchFor(float reach) { return std::clamp(0.055f * reach, 0.04f, 0.25f); }

namespace {

// A corner of a piece of a triangle, by the shares of the three corners.
using Shares = std::array<float, 3>;
using Piece = std::vector<Shares>;

// The triangles of a mesh, with a normal per place for what lies over them.
class Surface {
 public:
  explicit Surface(const Mesh& mesh)
      : mesh_(mesh),
        at_(reinterpret_cast<const Vector3*>(mesh.vertices)),
        normals_(reinterpret_cast<const Vector3*>(mesh.normals)) {
    for (int t = 0; t < mesh.triangleCount; ++t) {
      const std::array<int, 3> corners = CornersOf(t);
      const Vector3 normal = Vector3CrossProduct(
          Vector3Subtract(at_[corners[1]], at_[corners[0]]),
          Vector3Subtract(at_[corners[2]], at_[corners[0]]));
      for (const int corner : corners) {
        Vector3& sum = outward_[KeyOf(at_[corner])];
        sum = Vector3Add(sum, normal);
      }
    }
  }

  std::array<int, 3> CornersOf(int triangle) const {
    std::array<int, 3> corners{};
    for (int k = 0; k < 3; ++k) {
      corners[k] = mesh_.indices != nullptr ? mesh_.indices[3 * triangle + k]
                                            : 3 * triangle + k;
    }
    return corners;
  }
  Vector3 At(int corner) const { return at_[corner]; }

  Vector3 At(const std::array<int, 3>& corners, const Shares& shares) const {
    return Mixed(shares, [&](int k) { return at_[corners[k]]; });
  }

  // On the skin, or `over` above it.
  CellCorner CornerAt(const std::array<int, 3>& corners, const Shares& shares,
                      float over, float dice) const {
    const Vector3 out = Vector3Normalize(Mixed(shares, [&](int k) {
      return Vector3Normalize(outward_.at(KeyOf(at_[corners[k]])));
    }));
    CellCorner corner{
        .at = Vector3Add(At(corners, shares), Vector3Scale(out, over)),
        .normal = Vector3Normalize(
            Mixed(shares, [&](int k) { return normals_[corners[k]]; })),
        .dice = dice};
    if (mesh_.boneIndices == nullptr) {
      return corner;
    }
    std::map<unsigned char, float> weights;
    for (int k = 0; k < 3; ++k) {
      for (int b = 0; b < 4; ++b) {
        const float weight = mesh_.boneWeights[4 * corners[k] + b];
        if (weight > 0.0f) {
          weights[mesh_.boneIndices[4 * corners[k] + b]] += shares[k] * weight;
        }
      }
    }
    std::vector<std::pair<float, unsigned char>> most;
    most.reserve(weights.size());
    for (const auto& [bone, weight] : weights) {
      most.emplace_back(weight, bone);
    }
    std::ranges::sort(most, std::greater<>());
    most.resize(std::min<std::size_t>(most.size(), 4));
    float sum = 0.0f;
    for (const auto& [weight, bone] : most) {
      sum += weight;
    }
    for (std::size_t b = 0; b < most.size(); ++b) {
      corner.bones[b] = most[b].second;
      if (b > 0) {
        corner.weights[b - 1] = most[b].first / sum;
      }
    }
    return corner;
  }

 private:
  using Key = std::array<int, 3>;

  static Key KeyOf(const Vector3& at) {
    constexpr float kApart = 1e4f;
    return {static_cast<int>(std::lround(at.x * kApart)),
            static_cast<int>(std::lround(at.y * kApart)),
            static_cast<int>(std::lround(at.z * kApart))};
  }

  template <typename Of>
  static Vector3 Mixed(const Shares& shares, const Of& of) {
    Vector3 sum{};
    for (int k = 0; k < 3; ++k) {
      sum = Vector3Add(sum, Vector3Scale(of(k), shares[k]));
    }
    return sum;
  }

  const Mesh& mesh_;
  const Vector3* at_;
  const Vector3* normals_;
  std::map<Key, Vector3> outward_;
};

// The part of a piece on one side of a plane. `off` is the distance of a corner
// from it, over 0 for what stays.
template <typename Off>
Piece Clipped(const Piece& piece, const Off& off) {
  Piece left;
  for (std::size_t k = 0; k < piece.size(); ++k) {
    const Shares& from = piece[k];
    const Shares& to = piece[(k + 1) % piece.size()];
    const float here = off(from);
    const float there = off(to);
    if (here >= 0.0f) {
      left.push_back(from);
    }
    if ((here > 0.0f && there < 0.0f) || (here < 0.0f && there > 0.0f)) {
      const float share = here / (here - there);
      Shares& cut = left.emplace_back();
      for (int c = 0; c < 3; ++c) {
        cut[c] = std::lerp(from[c], to[c], share);
      }
    }
  }
  return left;
}

using Square = std::array<int, 3>;

// Pieces of the triangles by cell of the grid.
using Pieces = std::map<Square, std::vector<std::pair<int, Piece>>>;

// Cuts the triangles along the grid and keeps the pieces in the region.
Pieces CutAlong(const Mesh& mesh, const Surface& surface, const Region& region,
                float pitch) {
  const auto square = [pitch](float at) {
    return static_cast<int>(std::floor(at / pitch));
  };
  std::map<Square, bool> known;
  const auto held = [&](const Square& at) {
    const auto [found, added] = known.try_emplace(at);
    if (added) {
      found->second = Holds(region, at, pitch);
    }
    return found->second;
  };
  Pieces kept;
  for (int t = 0; t < mesh.triangleCount; ++t) {
    const std::array<int, 3> corners = surface.CornersOf(t);
    Vector3 low = surface.At(corners[0]);
    Vector3 high = low;
    for (const int corner : corners) {
      low = Vector3Min(low, surface.At(corner));
      high = Vector3Max(high, surface.At(corner));
    }
    bool some = false;
    for (int i = square(low.x); i <= square(high.x); ++i) {
      for (int j = square(low.y); j <= square(high.y); ++j) {
        for (int k = square(low.z); k <= square(high.z); ++k) {
          some = some || held({i, j, k});
        }
      }
    }
    if (!some) {
      continue;
    }
    std::vector<std::pair<Square, Piece>> pieces;
    pieces.emplace_back(
        Square{}, Piece{Shares{1.0f, 0.0f, 0.0f}, Shares{0.0f, 1.0f, 0.0f},
                        Shares{0.0f, 0.0f, 1.0f}});
    for (int axis = 0; axis < 3; ++axis) {
      std::vector<std::pair<Square, Piece>> split;
      for (const auto& [at, piece] : pieces) {
        for (int nth = square(Axis(low, axis)); nth <= square(Axis(high, axis));
             ++nth) {
          const auto from = [&](const Shares& shares) {
            return Axis(surface.At(corners, shares), axis) -
                   static_cast<float>(nth) * pitch;
          };
          Piece part = Clipped(Clipped(piece, from), [&](const Shares& shares) {
            return pitch - from(shares);
          });
          if (part.size() > 2) {
            Square there = at;
            there[axis] = nth;
            split.emplace_back(there, std::move(part));
          }
        }
      }
      pieces = std::move(split);
    }
    for (auto& [at, piece] : pieces) {
      if (held(at)) {
        kept[at].emplace_back(t, std::move(piece));
      }
    }
  }
  return kept;
}

// Leaves the largest group of cells that touch.
void KeepLargest(Pieces& pieces) {
  std::set<Square> left;
  for (const auto& [at, cut] : pieces) {
    left.insert(at);
  }
  std::set<Square> largest;
  while (!left.empty()) {
    std::set<Square> group;
    std::vector<Square> next = {*left.begin()};
    left.erase(left.begin());
    while (!next.empty()) {
      const Square at = next.back();
      next.pop_back();
      group.insert(at);
      for (int axis = 0; axis < 3; ++axis) {
        for (const int step : {-1, 1}) {
          Square beside = at;
          beside[axis] += step;
          if (left.erase(beside) > 0) {
            next.push_back(beside);
          }
        }
      }
    }
    if (group.size() > largest.size()) {
      largest = std::move(group);
    }
  }
  std::erase_if(pieces, [&largest](const auto& entry) {
    return !largest.contains(entry.first);
  });
}

// Lays the pieces over the skin, with a rim where they end.
std::vector<CellCorner> SkinOver(const Pieces& pieces, const Surface& surface,
                                 float pitch, uint32_t seed) {
  const float over = 0.08f * pitch;
  std::vector<CellCorner> skin;
  const auto cover = [&](const std::array<int, 3>& corners, const Square& at,
                         const Piece& piece) {
    const float dice =
        static_cast<float>(Hash(seed + 7 * at[2], at[0], at[1]) & 0xffff) /
        65536.0f;
    const auto put = [&](const Shares& shares, float up) {
      skin.push_back(surface.CornerAt(corners, shares, up, dice));
    };
    for (std::size_t k = 2; k < piece.size(); ++k) {
      put(piece[0], over);
      put(piece[k - 1], over);
      put(piece[k], over);
    }
    for (std::size_t k = 0; k < piece.size(); ++k) {
      const Shares& from = piece[k];
      const Shares& to = piece[(k + 1) % piece.size()];
      const Vector3 a = surface.At(corners, from);
      const Vector3 b = surface.At(corners, to);
      for (int axis = 0; axis < 3; ++axis) {
        for (const int step : {0, 1}) {
          const float plane = static_cast<float>(at[axis] + step) * pitch;
          Square beside = at;
          beside[axis] += 2 * step - 1;
          if (std::abs(Axis(a, axis) - plane) > 1e-3f * pitch ||
              std::abs(Axis(b, axis) - plane) > 1e-3f * pitch ||
              pieces.contains(beside)) {
            continue;
          }
          for (const auto& [shares, up] : {std::pair{from, -over},
                                           {to, -over},
                                           {to, over},
                                           {from, -over},
                                           {to, over},
                                           {from, over}}) {
            put(shares, up);
            skin.back().normal = {};
            Axis(skin.back().normal, axis) = static_cast<float>(2 * step - 1);
          }
        }
      }
    }
  };
  for (const auto& [at, cut] : pieces) {
    for (const auto& [triangle, piece] : cut) {
      cover(surface.CornersOf(triangle), at, piece);
    }
  }
  return skin;
}

// Blocks on some of the squares that are flat enough.
std::vector<Cuboid> BlocksOn(std::span<const SkinPoint> points,
                             const Pieces& pieces, float pitch, float samples,
                             Dice& dice) {
  const auto square = [pitch](float at) {
    return static_cast<int>(std::floor(at / pitch));
  };
  std::map<Place, Filled> filled;
  for (std::size_t p = 0; p < points.size(); ++p) {
    const auto [axis, side] = Outward(points[p].normal);
    const Vector3 at = points[p].at;
    const Place place{.axis = axis,
                      .side = side,
                      .i = square(Axis(at, (axis + 1) % 3)),
                      .j = square(Axis(at, (axis + 2) % 3)),
                      .layer = square(Axis(at, axis))};
    filled[place].points.push_back(p);
  }
  std::vector<Cuboid> blocks;
  for (const auto& [place, cell] : filled) {
    const float roll = dice.Next();
    const float height = dice.Next();
    const float full =
        static_cast<float>(cell.points.size()) / (samples * samples);
    Square at{};
    at[place.axis] = place.layer;
    at[(place.axis + 1) % 3] = place.i;
    at[(place.axis + 2) % 3] = place.j;
    if (full < 0.8f || roll > 0.16f || !pieces.contains(at)) {
      continue;
    }
    float low = 1e6f;
    float high = -1e6f;
    for (const std::size_t p : cell.points) {
      const float out =
          static_cast<float>(place.side) * Axis(points[p].at, place.axis);
      low = std::min(low, out);
      high = std::max(high, out);
    }
    if (high - low > 0.6f * pitch) {
      continue;
    }
    const float over = high + (height < 0.6f ? 0.25f : 0.6f) * pitch;
    const float under = low - 0.6f * pitch;
    Cuboid block{.axis = place.axis,
                 .side = static_cast<float>(place.side),
                 .bone = BoneOf(cell, points),
                 .pitch = 0.4f * pitch,
                 .rise = pitch,
                 .dice = dice.Next(),
                 .edges = Cuboid::kRight | Cuboid::kTop};
    for (int axis = 0; axis < 3; ++axis) {
      Axis(block.half, axis) = 0.5f * pitch;
      Axis(block.middle, axis) = (static_cast<float>(at[axis]) + 0.5f) * pitch;
    }
    Axis(block.half, place.axis) = 0.5f * (over - under);
    Axis(block.middle, place.axis) = block.side * 0.5f * (over + under);
    blocks.push_back(block);
  }
  return blocks;
}

}  // namespace

Infested Infest(const Mesh& mesh, float pitch, uint32_t seed) {
  // Per side of a cell.
  constexpr float kSamples = 4.0f;
  const std::vector<SkinPoint> points = Sampled(mesh, pitch / kSamples);
  if (points.empty()) {
    return {};
  }
  Dice dice(seed);
  const Region region = RegionOn(points, seed, dice);
  const Surface surface(mesh);
  Pieces pieces = CutAlong(mesh, surface, region, pitch);
  KeepLargest(pieces);
  return {.cells = BlocksOn(points, pieces, pitch, kSamples, dice),
          .skin = SkinOver(pieces, surface, pitch, seed)};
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

Instances::Look CellLook(uint32_t figure, float dissolve) {
  constexpr uint32_t kPhases = 97;
  return {.emission = static_cast<float>(figure % kPhases) / kPhases,
          .rimmed = dissolve};
}

PartCells::PartCells(std::span<const RigidPart> parts, Vector3 at, float reach,
                     uint32_t seed) {
  std::vector<Vector3> corners;
  std::vector<Vector3> normals;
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
  body.boneIndices = bones.data();
  body.boneWeights = weights.data();
  const Infested infested = Infest(body, PitchFor(reach), seed);
  mesh_ = MeshOf(infested.cells, infested.skin);
}

PartCells::~PartCells() { UnloadMesh(mesh_); }

void PartCells::Add(std::span<const RigidPart> parts,
                    const Instances::Look& look, Instances& into) {
  moved_.clear();
  for (std::size_t part = 0; part < inverse_.size(); ++part) {
    moved_.push_back(
        part < parts.size()
            ? MatrixMultiply(inverse_[part], Turned(parts[part].transform, {}))
            : MatrixIdentity());
  }
  into.Add(mesh_, moved_, MatrixIdentity(), look);
}

}  // namespace nanommo
