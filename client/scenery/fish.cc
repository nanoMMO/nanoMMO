#include "client/scenery/fish.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/render/triangles.h"
#include "client/scenery/atmosphere.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

constexpr float kShallowest = 0.3f;
constexpr float kDeepest = 0.8f;
constexpr float kSpacing = 5.0f;
constexpr float kApart = 12.0f;
constexpr float kNearTheMiddle = 60.0f;
constexpr float kRoam = 5.0f;
constexpr float kCruise = 0.5f;
constexpr float kSteer = 1.4f;
constexpr float kFollow = 2.5f;
constexpr float kSeen = 45.0f;
constexpr float kStartle = 4.5f;
constexpr float kGather = 5.0f;
constexpr float kFlee = 6.0f;
constexpr float kDart = 3.0f;
constexpr float kShore = 0.15f;
constexpr int kMostShown = 160;

struct Part {
  Vector3 a;
  Vector3 b;
  Vector3 c;
  float tone;
};

constexpr Vector3 kNose{0.5f, 0.0f, 0.0f};
constexpr Vector3 kBack{0.08f, 0.1f, 0.0f};
constexpr Vector3 kBelly{0.08f, -0.08f, 0.0f};
constexpr Vector3 kLeft{0.08f, 0.0f, -0.12f};
constexpr Vector3 kRight{0.08f, 0.0f, 0.12f};
constexpr Vector3 kRoot{-0.3f, 0.0f, 0.0f};
constexpr Vector3 kFinLeft{-0.5f, 0.0f, -0.13f};
constexpr Vector3 kFinRight{-0.5f, 0.0f, 0.13f};

constexpr std::array<Part, 10> kBody = {{
    {kNose, kBack, kRight, 0.0f},
    {kNose, kLeft, kBack, 0.0f},
    {kNose, kRight, kBelly, 0.55f},
    {kNose, kBelly, kLeft, 0.55f},
    {kRoot, kRight, kBack, -0.1f},
    {kRoot, kBack, kLeft, -0.1f},
    {kRoot, kBelly, kRight, 0.45f},
    {kRoot, kLeft, kBelly, 0.45f},
    {kRoot, kFinLeft, kFinRight, -0.2f},
    {kRoot, kFinRight, kFinLeft, -0.2f},
}};

constexpr int kCorners = 3 * static_cast<int>(kBody.size());

float Roll(uint32_t seed, int a, int b) {
  return static_cast<float>(Hash(seed, a, b) & 0xffff) / 65535.0f;
}

float Depth(const Terrain& terrain, Vector2 at) {
  return Terrain::kSeaLevel - terrain.Height(at.x, at.y);
}

bool InShallows(const Terrain& terrain, Vector2 at) {
  const float depth = Depth(terrain, at);
  return depth >= kShallowest && depth <= kDeepest;
}

float Turned(float from, float to, float most) {
  return from + std::clamp(std::remainder(to - from, kTurn), -most, most);
}

}  // namespace

Fish::Fish(const Terrain& terrain, const world::Shoals& shoals, Shader shader) {
  const int most = shoals.colors().empty() ? 0 : shoals.count();
  const uint32_t seed = terrain.seed() + 1789u;
  const float half = terrain.half_size();
  const int across = static_cast<int>(2.0f * half / kSpacing);
  std::vector<std::pair<float, Vector2>> spots;
  for (int j = 0; j < across; ++j) {
    for (int i = 0; i < across; ++i) {
      const LocalPlace own{
          .x = -half + (static_cast<float>(i) + Roll(seed, i, j)) * kSpacing,
          .z = -half +
               (static_cast<float>(j) + Roll(seed + 1, i, j)) * kSpacing};
      const Place there = terrain.InWorld(own);
      const Vector2 at{there.x, there.z};
      if (InShallows(terrain, at)) {
        spots.emplace_back(Roll(seed + 2, i, j) *
                               (kNearTheMiddle + Vector2Length({own.x, own.z})),
                           at);
      }
    }
  }
  std::ranges::sort(spots, {}, &std::pair<float, Vector2>::first);
  for (const auto& [rank, at] : spots) {
    if (static_cast<int>(shoals_.size()) >= most) {
      break;
    }
    if (std::ranges::any_of(shoals_, [&](const Shoal& shoal) {
          return Vector2Distance(shoal.home, at) < kApart;
        })) {
      continue;
    }
    const uint32_t own = Hash(seed, static_cast<int32_t>(shoals_.size()), 3);
    Shoal shoal{.home = at,
                .at = at,
                .to = at,
                .yaw = kTurn * Roll(own, 0, 0),
                .seed = own};
    Color color = GetColor(shoals.colors(static_cast<int>(
        Roll(own, 0, 1) * (static_cast<float>(shoals.colors_size()) - 0.01f))));
    color.a = 255;
    const int count = 5 + static_cast<int>(Roll(own, 0, 2) * 3.99f);
    const float length = 0.3f + 0.12f * Roll(own, 0, 3);
    for (int k = 0; k < count; ++k) {
      const float turn = 2.4f * static_cast<float>(k);
      const float out = 0.3f * std::sqrt(static_cast<float>(k) + 0.5f);
      const Vector2 slot{1.3f * out * std::cos(turn), out * std::sin(turn)};
      const float phase = kTurn * Roll(own, k, 4);
      shoal.fish.push_back(
          {.at = Vector2Add(at, Vector2Rotate(slot, shoal.yaw)),
           .slot = slot,
           .yaw = shoal.yaw,
           .length = length * (0.85f + 0.3f * Roll(own, k, 5)),
           .phase = phase,
           .beat = phase,
           .color = ColorBrightness(color, 0.16f * Roll(own, k, 6) - 0.08f)});
    }
    shoals_.push_back(std::move(shoal));
  }

  Mesh mesh{};
  mesh.vertexCount = kMostShown * kCorners;
  mesh.triangleCount = mesh.vertexCount / 3;
  mesh.vertices =
      static_cast<float*>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
  mesh.normals =
      static_cast<float*>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
  mesh.colors = static_cast<unsigned char*>(MemAlloc(mesh.vertexCount * 4));
  UploadMesh(&mesh, true);
  model_ = LoadModelFromMesh(mesh);
  model_.materials[0].shader = shader;
}

Fish::~Fish() { UnloadModel(model_); }

void Fish::Update(float seconds, const Terrain& terrain, Vector3 eye,
                  const std::vector<Figure>& figures) {
  clock_ += seconds;
  positions_.clear();
  normals_.clear();
  colors_.clear();
  for (Shoal& shoal : shoals_) {
    for (const Figure& figure : figures) {
      const Vector2 at{figure.position.x, figure.position.z};
      if (!figure.monster && !figure.npc && shoal.scared < kGather - 1.0f &&
          Vector2Distance(at, shoal.at) < kStartle) {
        Startle(shoal, at, terrain);
      }
    }
    Swim(shoal, seconds, terrain);
    if (Vector2Distance(shoal.at, {eye.x, eye.z}) > kSeen) {
      continue;
    }
    for (const Swimmer& fish : shoal.fish) {
      if (static_cast<int>(positions_.size() / 3) < kMostShown * kCorners) {
        Add(fish, terrain);
      }
    }
  }
  shown_ = static_cast<int>(positions_.size() / 3);
  if (shown_ == 0) {
    return;
  }
  const Mesh& mesh = model_.meshes[0];
  UpdateMeshBuffer(mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION,
                   positions_.data(),
                   static_cast<int>(positions_.size() * sizeof(float)), 0);
  UpdateMeshBuffer(mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL,
                   normals_.data(),
                   static_cast<int>(normals_.size() * sizeof(float)), 0);
  UpdateMeshBuffer(mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR,
                   colors_.data(), static_cast<int>(colors_.size()), 0);
}

void Fish::Swim(Shoal& shoal, float seconds, const Terrain& terrain) const {
  shoal.scared = std::max(shoal.scared - seconds, 0.0f);
  const float fright = shoal.scared / kGather;
  const Vector2 way = Vector2Subtract(shoal.to, shoal.at);
  if (Vector2Length(way) < 0.5f) {
    shoal.to = Wander(shoal, terrain);
  }
  shoal.yaw = Turned(shoal.yaw, std::atan2(way.y, way.x), kSteer * seconds);
  const float pace =
      kCruise * (1.0f + 3.0f * fright) *
      (0.6f + 0.4f * std::sin(clock_ * 0.7f + kTurn * Roll(shoal.seed, 0, 9)));
  const Vector2 next = Vector2Add(
      shoal.at,
      Vector2Scale({std::cos(shoal.yaw), std::sin(shoal.yaw)}, pace * seconds));
  if (InShallows(terrain, next)) {
    shoal.at = next;
  } else {
    shoal.to = Wander(shoal, terrain);
    const Vector2 back = Vector2Subtract(shoal.to, shoal.at);
    shoal.yaw = std::atan2(back.y, back.x);
  }
  for (Swimmer& fish : shoal.fish) {
    const Vector2 jitter{0.08f * std::sin(clock_ * 0.9f + fish.phase),
                         0.08f * std::cos(clock_ * 0.7f + 2.0f * fish.phase)};
    const Vector2 slot = Vector2Add(
        shoal.at, Vector2Rotate(Vector2Scale(Vector2Add(fish.slot, jitter),
                                             1.0f + 2.5f * fright),
                                shoal.yaw));
    Vector2 moved = Vector2Add(Vector2Scale(fish.dart, seconds),
                               Vector2Scale(Vector2Subtract(slot, fish.at),
                                            std::min(1.0f, kFollow * seconds)));
    fish.dart = Vector2Scale(fish.dart, std::exp(-3.0f * seconds));
    if (Depth(terrain, Vector2Add(fish.at, moved)) <
        std::min(kShore, Depth(terrain, fish.at))) {
      moved = {};
      fish.dart = {};
    }
    fish.at = Vector2Add(fish.at, moved);
    const float speed = seconds > 0.0f ? Vector2Length(moved) / seconds : 0.0f;
    if (speed > 0.05f) {
      fish.yaw = Turned(fish.yaw, std::atan2(moved.y, moved.x), 5.0f * seconds);
    }
    fish.beat += seconds * std::min(6.0f + 25.0f * speed, 40.0f);
  }
}

Vector2 Fish::Wander(Shoal& shoal, const Terrain& terrain) {
  for (int tries = 0; tries < 6; ++tries) {
    ++shoal.rolls;
    const float turn = kTurn * Roll(shoal.seed, shoal.rolls, 7);
    const float out = kRoam * std::sqrt(Roll(shoal.seed, shoal.rolls, 8));
    const Vector2 to{shoal.home.x + out * std::cos(turn),
                     shoal.home.y + out * std::sin(turn)};
    if (InShallows(terrain, to)) {
      return to;
    }
  }
  return shoal.home;
}

void Fish::Startle(Shoal& shoal, Vector2 from, const Terrain& terrain) {
  shoal.scared = kGather;
  const Vector2 away = Vector2Normalize(Vector2Subtract(shoal.at, from));
  for (const float turn : {0.0f, 0.8f, -0.8f, 1.6f, -1.6f}) {
    const Vector2 way = Vector2Rotate(away, turn);
    const Vector2 to = Vector2Add(shoal.at, Vector2Scale(way, kFlee));
    if (InShallows(terrain, to)) {
      shoal.to = to;
      shoal.yaw = std::atan2(way.y, way.x);
      break;
    }
  }
  for (Swimmer& fish : shoal.fish) {
    ++shoal.rolls;
    const float spread = 1.2f * (Roll(shoal.seed, shoal.rolls, 10) - 0.5f);
    const float speed =
        kDart * (0.7f + 0.6f * Roll(shoal.seed, shoal.rolls, 11));
    const Vector2 off =
        Vector2Rotate(Vector2Normalize(Vector2Subtract(fish.at, from)), spread);
    fish.dart = Vector2Scale(off, speed);
    fish.yaw = std::atan2(off.y, off.x);
  }
}

void Fish::Add(const Swimmer& fish, const Terrain& terrain) {
  const float y = Terrain::kSeaLevel -
                  std::clamp(0.45f * Depth(terrain, fish.at), 0.14f, 0.4f);
  const float swing = 0.3f * std::sin(fish.beat);
  const Vector2 ahead{std::cos(fish.yaw), std::sin(fish.yaw)};
  const auto place = [&](Vector3 p) {
    if (p.x < 0.0f) {
      const Vector2 bent = Vector2Rotate({p.x, p.z}, swing * p.x / kFinLeft.x);
      p = {bent.x, p.y, bent.y};
    }
    p = Vector3Scale(p, fish.length);
    return Vector3{fish.at.x + p.x * ahead.x - p.z * ahead.y, y + p.y,
                   fish.at.y + p.x * ahead.y + p.z * ahead.x};
  };
  for (const Part& part : kBody) {
    const std::array<Vector3, 3> corners = {place(part.a), place(part.b),
                                            place(part.c)};
    const Vector3 normal = FaceNormal(corners[0], corners[1], corners[2]);
    const Color color = ColorBrightness(fish.color, part.tone);
    for (const Vector3& corner : corners) {
      positions_.insert(positions_.end(), {corner.x, corner.y, corner.z});
      normals_.insert(normals_.end(), {normal.x, normal.y, normal.z});
      colors_.insert(colors_.end(), {color.r, color.g, color.b, 255});
    }
  }
}

void Fish::Draw() const {
  Mesh shown = model_.meshes[0];
  shown.vertexCount = shown_;
  shown.triangleCount = shown_ / 3;
  DrawMesh(shown, model_.materials[0], MatrixIdentity());
}

}  // namespace nanommo
