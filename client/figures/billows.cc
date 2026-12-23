#include "client/figures/billows.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/figures/growth.h"
#include "client/render/glsl.h"

namespace nanommo {

namespace {

/// Same as in billows.glsl.
constexpr int kBumps = 22;

/// Icosphere with shared corners. Each round splits a triangle into four.
class Sphere {
 public:
  Sphere() {
    constexpr float kGolden = 1.618034f;
    for (const Vector3& corner :
         {Vector3{-1, kGolden, 0}, Vector3{1, kGolden, 0},
          Vector3{-1, -kGolden, 0}, Vector3{1, -kGolden, 0},
          Vector3{0, -1, kGolden}, Vector3{0, 1, kGolden},
          Vector3{0, -1, -kGolden}, Vector3{0, 1, -kGolden},
          Vector3{kGolden, 0, -1}, Vector3{kGolden, 0, 1},
          Vector3{-kGolden, 0, -1}, Vector3{-kGolden, 0, 1}}) {
      corners_.push_back(Vector3Normalize(corner));
    }
    indices_ = {0, 11, 5, 0, 5,  1,  0,  1,  7,  0,  7, 10, 0, 10, 11,
                1, 5,  9, 5, 11, 4,  11, 10, 2,  10, 7, 6,  7, 1,  8,
                3, 9,  4, 3, 4,  2,  3,  2,  6,  3,  6, 8,  3, 8,  9,
                4, 9,  5, 2, 4,  11, 6,  2,  10, 8,  6, 7,  9, 8,  1};
  }

  void Split() {
    std::map<std::pair<uint16_t, uint16_t>, uint16_t> halves;
    const auto half = [&](uint16_t a, uint16_t b) {
      const auto [found, added] = halves.try_emplace(
          std::minmax(a, b), static_cast<uint16_t>(corners_.size()));
      if (added) {
        corners_.push_back(
            Vector3Normalize(Vector3Add(corners_[a], corners_[b])));
      }
      return found->second;
    };
    std::vector<uint16_t> split;
    for (std::size_t i = 0; i < indices_.size(); i += 3) {
      const uint16_t a = indices_[i];
      const uint16_t b = indices_[i + 1];
      const uint16_t c = indices_[i + 2];
      const uint16_t ab = half(a, b);
      const uint16_t bc = half(b, c);
      const uint16_t ca = half(c, a);
      split.insert(split.end(), {a, ab, ca, ab, b, bc, ca, bc, c, ab, bc, ca});
    }
    indices_ = std::move(split);
  }

  const std::vector<Vector3>& corners() const { return corners_; }
  const std::vector<uint16_t>& indices() const { return indices_; }

 private:
  std::vector<Vector3> corners_;
  std::vector<uint16_t> indices_;
};

// Middles and radii of the balls whose union is a lobe of about radius 1. A few
// are large and the rest small, since bumps of one size look like a football.
std::array<Vector4, kBumps> Bumps() {
  constexpr float kGoldenAngle = 2.39996f;
  constexpr int kLarge = 6;
  Dice dice(11);
  std::array<Vector4, kBumps> bumps;
  for (int i = 0; i < kBumps; ++i) {
    const bool large = i < kLarge;
    const int count = large ? kLarge : kBumps - kLarge;
    const int k = large ? i : i - kLarge;
    const float y = std::clamp(
        1.0f -
            2.0f * (static_cast<float>(k) + 0.5f) / static_cast<float>(count) +
            dice.Between(-0.12f, 0.12f),
        -1.0f, 1.0f);
    const float turn =
        kGoldenAngle * static_cast<float>(k) + dice.Between(-0.7f, 0.7f);
    const float across = std::sqrt(1.0f - y * y);
    const float radius =
        large ? dice.Between(0.58f, 0.7f) : dice.Between(0.2f, 0.42f);
    const float out =
        (large ? dice.Between(0.9f, 0.98f) : dice.Between(0.94f, 1.08f)) -
        radius;
    bumps[i] = {out * across * std::sin(turn), out * y,
                out * across * std::cos(turn), radius};
  }
  return bumps;
}

}  // namespace

Billows::Billows()
    : shader_(LoadGlslFiles("billows.vert", "billows.frag")),
      mvp_(GetShaderLocation(shader_, "mvp")) {
  Sphere sphere;
  sphere.Split();
  sphere.Split();
  std::vector<uint16_t> indices = sphere.indices();
  coarse_ = {.first = 0, .count = static_cast<int>(indices.size())};
  sphere.Split();
  fine_ = {.first = coarse_.count,
           .count = static_cast<int>(sphere.indices().size())};
  indices.insert(indices.end(), sphere.indices().begin(),
                 sphere.indices().end());
  corners_ = rlLoadVertexBuffer(
      sphere.corners().data(),
      static_cast<int>(sphere.corners().size() * sizeof(Vector3)), false);
  indices_ = rlLoadVertexBufferElement(
      indices.data(), static_cast<int>(indices.size() * sizeof(uint16_t)),
      false);
  attributes_ = {GetShaderLocationAttrib(shader_, "place"),
                 GetShaderLocationAttrib(shader_, "turn"),
                 GetShaderLocationAttrib(shader_, "state"),
                 GetShaderLocationAttrib(shader_, "core"),
                 GetShaderLocationAttrib(shader_, "smoke")};
  const std::array<Vector4, kBumps> bumps = Bumps();
  SetShaderValueV(shader_, GetShaderLocation(shader_, "bumps"), bumps.data(),
                  SHADER_UNIFORM_VEC4, kBumps);
}

Billows::~Billows() {
  for (int i = 0; i < kBuffers; ++i) {
    if (arrays_[i] != 0) {
      rlUnloadVertexArray(arrays_[i]);
      rlUnloadVertexBuffer(buffers_[i]);
    }
  }
  rlUnloadVertexBuffer(corners_);
  rlUnloadVertexBuffer(indices_);
  UnloadShader(shader_);
}

void Billows::Add(const Lobe& lobe) {
  if (lobe.radius <= 0.01f || lobe.left <= 0.0f) {
    return;
  }
  lobes_.push_back({.place = {lobe.at.x, lobe.at.y, lobe.at.z, lobe.radius},
                    .turn = lobe.turn,
                    .state = {lobe.heat, lobe.left, lobe.lumps, lobe.seed},
                    .core = {lobe.core.x, lobe.core.y, lobe.core.z, lobe.lit},
                    .smoke = lobe.smoke});
}

int Billows::triangles() const { return lobes() * fine_.count / 3; }

void Billows::Bind(int buffer) {
  arrays_[buffer] = rlLoadVertexArray();
  rlEnableVertexArray(arrays_[buffer]);
  rlEnableVertexBuffer(corners_);
  rlSetVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION, 3, RL_FLOAT,
                       false, sizeof(Vector3), 0);
  rlEnableVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION);
  rlEnableVertexBufferElement(indices_);
  buffers_[buffer] = rlLoadVertexBuffer(
      nullptr, rooms_[buffer] * static_cast<int>(sizeof(Instance)), true);
  constexpr std::array<int, 5> kOffsets = {
      offsetof(Instance, place), offsetof(Instance, turn),
      offsetof(Instance, state), offsetof(Instance, core),
      offsetof(Instance, smoke)};
  for (std::size_t i = 0; i < attributes_.size(); ++i) {
    const int place = attributes_[i];
    if (place < 0) {
      continue;
    }
    const bool color = i + 1 == attributes_.size();
    rlSetVertexAttribute(place, 4, color ? RL_UNSIGNED_BYTE : RL_FLOAT, color,
                         sizeof(Instance), kOffsets[i]);
    rlEnableVertexAttribute(place);
    rlSetVertexAttributeDivisor(place, 1);
  }
  rlDisableVertexArray();
}

void Billows::Send(Vector3 eye) {
  if (lobes_.empty()) {
    return;
  }
  std::ranges::sort(lobes_, {}, [&](const Instance& lobe) {
    const Vector4& at = lobe.place;
    return Vector3Distance({at.x, at.y, at.z}, eye) - at.w;
  });
  sent_ = (sent_ + 1) % kBuffers;
  if (lobes() > rooms_[sent_]) {
    if (arrays_[sent_] != 0) {
      rlUnloadVertexArray(arrays_[sent_]);
      rlUnloadVertexBuffer(buffers_[sent_]);
    }
    constexpr int kLeast = 64;
    rooms_[sent_] = std::max(2 * lobes(), kLeast);
    Bind(sent_);
  }
  rlUpdateVertexBuffer(buffers_[sent_], lobes_.data(),
                       lobes() * static_cast<int>(sizeof(Instance)), 0);
}

void Billows::Draw(bool coarse) const {
  if (lobes_.empty()) {
    return;
  }
  // With more, a lobe is a few pixels, or the frame is short of time.
  constexpr int kMostFine = 160;
  const Ball& ball = coarse || lobes() > kMostFine ? coarse_ : fine_;
  rlDrawRenderBatchActive();
  rlEnableShader(shader_.id);
  rlSetUniformMatrix(
      mvp_, MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()));
  rlEnableVertexArray(arrays_[sent_]);
  rlDrawVertexArrayElementsInstanced(ball.first, ball.count, nullptr, lobes());
  rlDisableVertexArray();
  rlDisableShader();
}

}  // namespace nanommo
