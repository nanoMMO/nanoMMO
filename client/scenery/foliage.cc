#include "client/scenery/foliage.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/scenery/chunks.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

struct Detail {
  // Of the leaves that cover a clump up close.
  float share;
  // In meters, to where they thin out and to where they end.
  float near;
  float reach;
};

Detail DetailOf(LeafDetail detail) {
  switch (detail) {
    case LeafDetail::kNone:
      return {.share = 0.0f, .near = 1.0f, .reach = 0.0f};
    case LeafDetail::kLow:
      return {.share = 0.55f, .near = 12.0f, .reach = 60.0f};
    case LeafDetail::kHigh:
      break;
  }
  return {.share = 1.0f, .near = 18.0f, .reach = 120.0f};
}

constexpr float kThinning = 1.25f;
// To where a leaf has its rounder edge, for a leaf 1 long.
constexpr float kRounded = 34.0f;
// Across, for 1 along, of a leaf and of a spray of needles. foliage.vert has
// the same.
constexpr float kWide = 0.62f;
constexpr float kSprayWide = 0.36f;
// Leaves over each place of a clump.
constexpr float kLayers = 1.5f;

// A corner of the pattern. A leaf is a kite of two triangles from afar, and has
// a rounder edge of four up close, both with a crease from its foot to its tip.
//
//         5               5
//        /|\             /|\  tip
//       / | \           3 | 4
//      6  |  7         |  |  |
//       \ | /          1  |  2
//        \|/            \ | /
//         0               0
struct LeafCorner {
  // From the middle of a unit ball to the leaf's foot, and its number.
  Vector4 grows;
  // Across the leaf, along it, its dice, and which corner of its triangle this
  // is, for the wires.
  Vector4 corner;
};
constexpr int kCorners = 8;
constexpr std::array<uint16_t, 6> kFar = {0, 5, 6, 0, 7, 5};
constexpr std::array<uint16_t, 12> kNear = {0, 5, 3, 0, 3, 1, 0, 4, 5, 0, 2, 4};

float Unit(uint32_t hash) {
  return static_cast<float>(hash >> 8) * (1.0f / 16777216.0f);
}

float Fraction(double value) {
  return static_cast<float>(value - std::floor(value));
}

std::vector<LeafCorner> Pattern() {
  constexpr uint32_t kSeed = 70003;
  std::vector<LeafCorner> pattern;
  pattern.reserve(static_cast<std::size_t>(kCorners) * Foliage::kLeaves);
  for (int k = 0; k < Foliage::kLeaves; ++k) {
    // The R2 sequence, whose first points are spread as evenly as all of them.
    const float y = 1.0f - 2.0f * Fraction(0.7548776662466927 * (k + 0.5));
    const float around = 2.0f * PI * Fraction(0.5698402909980532 * (k + 0.5));
    const float out = std::sqrt(std::max(0.0f, 1.0f - y * y));
    const Vector4 grows{out * std::cos(around), y, out * std::sin(around),
                        static_cast<float>(k)};
    const float dice = Unit(Hash(kSeed, k, 0));
    pattern.push_back({grows, {0.0f, 0.0f, dice, 0.0f}});
    pattern.push_back({grows, {-0.9f, 0.26f, dice, 1.0f}});
    pattern.push_back({grows, {0.9f, 0.26f, dice, 1.0f}});
    pattern.push_back({grows, {-0.78f, 0.6f, dice, 2.0f}});
    pattern.push_back({grows, {0.78f, 0.6f, dice, 2.0f}});
    pattern.push_back({grows, {0.0f, 1.0f, dice, 1.0f}});
    pattern.push_back({grows, {-1.0f, 0.42f, dice, 2.0f}});
    pattern.push_back({grows, {1.0f, 0.42f, dice, 2.0f}});
  }
  return pattern;
}

// Of all leaves from afar, and then of all leaves up close.
std::vector<uint16_t> Indices() {
  std::vector<uint16_t> indices;
  indices.reserve((kFar.size() + kNear.size()) * Foliage::kLeaves);
  const auto add = [&indices](std::span<const uint16_t> corners) {
    for (int k = 0; k < Foliage::kLeaves; ++k) {
      for (const uint16_t corner : corners) {
        indices.push_back(static_cast<uint16_t>(kCorners * k + corner));
      }
    }
  };
  add(kFar);
  add(kNear);
  return indices;
}

// Of an ellipsoid, by Thomsen's formula.
float AreaOf(Vector3 reach) {
  constexpr float kPower = 1.6075f;
  const float x = std::pow(reach.x, kPower);
  const float y = std::pow(reach.y, kPower);
  const float z = std::pow(reach.z, kPower);
  return 4.0f * PI * std::pow((x * y + x * z + y * z) / 3.0f, 1.0f / kPower);
}

// Those that cover a clump up close.
float LeavesOn(const LeafClump& clump, float length) {
  const bool tier = clump.boughs > 0;
  const float area =
      tier ? PI * clump.reach.x * std::hypot(clump.reach.x, clump.belly)
           : 0.5f * (AreaOf(clump.reach) +
                     AreaOf({clump.reach.x, clump.belly, clump.reach.z}));
  const float leaf = 0.5f * (tier ? kSprayWide : kWide) * length * length;
  return std::clamp(kLayers * area / leaf, 24.0f,
                    static_cast<float>(Foliage::kLeaves));
}

}  // namespace

float LeavesLeft(float metres, LeafDetail detail) {
  const Detail own = DetailOf(detail);
  if (metres >= own.reach) {
    return 0.0f;
  }
  return own.share *
         std::pow(std::min(1.0f, own.near / std::max(metres, 0.01f)),
                  kThinning);
}

float LeavesReach(LeafDetail detail) { return DetailOf(detail).reach; }

Foliage::Foliage(ProgramPool& programs, std::span<const Leafage> trees)
    : program_(programs, "foliage.vert", "foliage.frag") {
  for (const Leafage& tree : trees) {
    if (tree.clumps.empty()) {
      continue;
    }
    constexpr float kMost = std::numeric_limits<float>::max();
    Tree& own = trees_.emplace_back();
    own.first = static_cast<int>(clumps_.size());
    own.count = static_cast<int>(tree.clumps.size());
    own.box = {{kMost, kMost, kMost}, {-kMost, -kMost, -kMost}};
    for (const LeafClump& clump : tree.clumps) {
      const float wide =
          std::max(clump.reach.x, clump.reach.z) + 2.0f * tree.leaf;
      own.box.min = Vector3Min(
          own.box.min,
          Vector3Subtract(clump.middle,
                          {wide, clump.belly + 2.0f * tree.leaf, wide}));
      own.box.max = Vector3Max(
          own.box.max,
          Vector3Add(clump.middle,
                     {wide, clump.reach.y + 2.0f * tree.leaf, wide}));
      // Leaves of the clump's own color would break up a crown in one ink.
      const Color color = ColorLerp(tree.crown.color, clump.color, 0.45f);
      const auto nth = static_cast<int>(clumps_.size());
      clumps_.push_back(
          {.middle = {clump.middle.x, clump.middle.y, clump.middle.z,
                      clump.turn},
           .reach = clump.boughs > 0
                        ? Vector4{clump.reach.x, clump.belly,
                                  static_cast<float>(clump.boughs), -1.0f}
                        : Vector4{clump.reach.x, clump.reach.y, clump.reach.z,
                                  clump.belly},
           .crown = {tree.crown.middle.x, tree.crown.middle.y,
                     tree.crown.middle.z,
                     static_cast<float>(color.r * 65536 + color.g * 256 +
                                        color.b)},
           .leaf = {tree.leaf, Unit(Hash(70001, nth, 0)),
                    LeavesOn(clump, tree.leaf), tree.leaf}});
    }
  }

  vertices_ = rlLoadVertexArray();
  rlEnableVertexArray(vertices_);
  const std::vector<LeafCorner> pattern = Pattern();
  pattern_ = rlLoadVertexBuffer(
      pattern.data(), static_cast<int>(pattern.size() * sizeof(LeafCorner)),
      false);
  const auto fixed = [](int place, std::size_t offset) {
    if (place >= 0) {
      rlSetVertexAttribute(place, 4, RL_FLOAT, false, sizeof(LeafCorner),
                           static_cast<int>(offset));
      rlEnableVertexAttribute(place);
    }
  };
  fixed(GetShaderLocationAttrib(program_.shader(), "grows"),
        offsetof(LeafCorner, grows));
  fixed(GetShaderLocationAttrib(program_.shader(), "corner"),
        offsetof(LeafCorner, corner));
  const std::vector<uint16_t> indices = Indices();
  indices_ = rlLoadVertexBufferElement(
      indices.data(), static_cast<int>(indices.size() * sizeof(uint16_t)),
      false);
  attributes_ = {GetShaderLocationAttrib(program_.shader(), "middle"),
                 GetShaderLocationAttrib(program_.shader(), "reach"),
                 GetShaderLocationAttrib(program_.shader(), "crown"),
                 GetShaderLocationAttrib(program_.shader(), "leaf")};
  for (const int place : attributes_) {
    if (place >= 0) {
      rlEnableVertexAttribute(place);
      rlSetVertexAttributeDivisor(place, 1);
    }
  }
  for (unsigned int& buffer : buffers_) {
    buffer = rlLoadVertexBuffer(
        nullptr,
        static_cast<int>(std::max<std::size_t>(clumps_.size(), 1) *
                         sizeof(Instance)),
        true);
  }
  rlDisableVertexArray();
}

Foliage::~Foliage() {
  rlUnloadVertexArray(vertices_);
  rlUnloadVertexBuffer(pattern_);
  rlUnloadVertexBuffer(indices_);
  for (const unsigned int buffer : buffers_) {
    rlUnloadVertexBuffer(buffer);
  }
}

void Foliage::Gather(const Camera3D& camera, const Matrix& view_projection,
                     const Atmosphere& atmosphere, LeafDetail detail) {
  for (Pile& pile : shown_) {
    pile.clear();
  }
  const float reach = std::min(DetailOf(detail).reach, atmosphere.fog_far);
  const Vector3 focus = FocusOf(camera);
  for (const Tree& tree : trees_) {
    const Instance& any = clumps_[tree.first];
    const float lift = lift_ ? lift_(any.middle.x, any.middle.z) : 0.0f;
    BoundingBox box = tree.box;
    box.min.y += lift;
    box.max.y += lift;
    if (!InSight(box, camera.position, view_projection, reach)) {
      continue;
    }
    for (int k = tree.first; k < tree.first + tree.count; ++k) {
      Instance clump = clumps_[k];
      clump.middle.y += lift;
      clump.crown.y += lift;
      const Vector3 middle{clump.middle.x, clump.middle.y, clump.middle.z};
      const float away = std::min(Vector3Distance(middle, camera.position),
                                  Vector3Distance(middle, focus));
      const float left = LeavesLeft(away, detail);
      if (left <= 0.0f) {
        continue;
      }
      const float full = clump.leaf.z;
      clump.leaf.z = std::max(full * left, std::min(full, 14.0f));
      // Fewer leaves cover as much, and shrink to nothing where they end.
      const float ends = Clamp((reach - away) / (0.2f * reach), 0.0f, 1.0f);
      clump.leaf.x *= std::sqrt(full / clump.leaf.z) * ends;
      const float halved =
          2.0f * std::log2(static_cast<float>(kLeaves) / clump.leaf.z);
      const auto step = static_cast<std::size_t>(
          std::clamp(halved, 0.0f, static_cast<float>(kSteps - 1)));
      const bool close = away < kRounded * clump.leaf.w;
      shown_.at(close ? kSteps + step : step).push_back(clump);
    }
  }
}

void Foliage::Draw(const Camera3D& camera, const Matrix& view_projection,
                   const Atmosphere& atmosphere, const Parting* parting,
                   LeafDetail detail) {
  draws_ = 0;
  triangles_ = 0;
  if (detail == LeafDetail::kNone) {
    return;
  }
  Gather(camera, view_projection, atmosphere, detail);
  upload_.clear();
  for (const Pile& pile : shown_) {
    upload_.insert(upload_.end(), pile.begin(), pile.end());
  }
  if (upload_.empty()) {
    return;
  }
  if (parting != nullptr) {
    parting->Shade(program_, false);
  } else {
    constexpr Vector4 kClose{0.3f, 1.0f, 0.0f, 0.0f};
    program_.Set("lens", camera.position);
    program_.Set("leavesGive", kClose);
  }
  program_.Set("eye", camera.position);
  const float clock = breeze_.clock();
  program_.Set("clock", clock);
  const Vector3 wind = breeze_.wind();
  program_.Set("wind", wind);
  const Vector2 drift = breeze_.drift();
  program_.Set("drift", drift);
  program_.Set("mvp", view_projection);

  rlDrawRenderBatchActive();
  turn_ = (turn_ + 1) % buffers_.size();
  rlDisableBackfaceCulling();
  rlEnableVertexArray(vertices_);
  rlUpdateVertexBuffer(buffers_[turn_], upload_.data(),
                       static_cast<int>(upload_.size() * sizeof(Instance)), 0);
  rlEnableShader(program_.shader().id);
  std::size_t first = 0;
  for (std::size_t nth = 0; nth < shown_.size(); ++nth) {
    const auto count = static_cast<int>(shown_[nth].size());
    if (count == 0) {
      continue;
    }
    constexpr std::array<std::size_t, 4> kParts = {
        offsetof(Instance, middle), offsetof(Instance, reach),
        offsetof(Instance, crown), offsetof(Instance, leaf)};
    rlEnableVertexBuffer(buffers_[turn_]);
    for (std::size_t part = 0; part < kParts.size(); ++part) {
      if (attributes_[part] >= 0) {
        rlSetVertexAttribute(
            attributes_[part], 4, RL_FLOAT, false, sizeof(Instance),
            static_cast<int>(first * sizeof(Instance) + kParts[part]));
      }
    }
    const bool close = nth >= kSteps;
    const auto step = static_cast<float>(nth % kSteps);
    const int leaves = std::min(
        kLeaves, static_cast<int>(std::ceil(static_cast<float>(kLeaves) *
                                            std::exp2(-0.5f * step))));
    const auto corners =
        static_cast<int>(leaves * (close ? kNear.size() : kFar.size()));
    rlDrawVertexArrayElementsInstanced(
        close ? static_cast<int>(kLeaves * kFar.size()) : 0, corners, nullptr,
        count);
    first += count;
    ++draws_;
    triangles_ += count * corners / 3;
  }
  rlDisableVertexBuffer();
  rlDisableVertexArray();
  rlEnableBackfaceCulling();
  rlDisableShader();
}

}  // namespace nanommo
