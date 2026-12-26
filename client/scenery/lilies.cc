#include "client/scenery/lilies.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/render/triangles.h"
#include "client/scenery/sea.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// In meters of water.
constexpr float kShallowest = 0.3f;
constexpr float kDeepest = 1.5f;
constexpr int kPatch = 18;
constexpr float kPatchesApart = 5.0f;

constexpr float kSeen = 60.0f;
// In meters over the water, which leaves the waves under them.
constexpr float kAfloat = 0.03f;
constexpr float kRim = 0.05f;

// In meters round a wader, and in meters a second.
constexpr float kReach = 0.35f;
constexpr float kPush = 1.6f;
constexpr float kHomeward = 0.7f;
constexpr float kDrag = 1.5f;
constexpr float kCalm = 0.6f;

constexpr int kSides = 11;
constexpr int kOuterPetals = 7;
constexpr int kInnerPetals = 5;
constexpr int kPadFaces = 3 * kSides;
constexpr int kBloomFaces = 4 * (kOuterPetals + kInnerPetals) + 5;
constexpr Color kHeart{246, 196, 72, 255};

float Roll(uint32_t seed, int a, int b) {
  return static_cast<float>(Hash(seed, a, b) & 0xffff) / 65535.0f;
}

Vector2 Toward(float turn, float out) {
  return {out * std::cos(turn), out * std::sin(turn)};
}

float Depth(const Terrain& terrain, Vector2 at) {
  return Terrain::kSeaLevel - terrain.Height(at.x, at.y);
}

bool Floats(const Terrain& terrain, Vector2 at) {
  const float depth = Depth(terrain, at);
  return depth >= kShallowest && depth <= kDeepest;
}

}  // namespace

std::vector<Lily> PlaceLilies(const Terrain& terrain, const world::Lake& lake) {
  const world::Lilies& given = lake.lilies();
  std::vector<Lily> lilies;
  if (lake.across() <= 0.0f || given.colors().empty()) {
    return lilies;
  }
  const auto count = static_cast<int>(given.count());
  const uint32_t seed = terrain.seed() + 2203u;
  const auto [x, z] = terrain.InWorld(
      LakeMiddle(terrain.seed(), {.across = lake.across(), .out = lake.out()}));
  std::vector<Vector2> patches;
  for (int roll = 0;
       roll < 60 * count && static_cast<int>(lilies.size()) < count; ++roll) {
    const Vector2 middle = Vector2Add(
        {x, z},
        Toward(kTurn * Roll(seed, roll, 0),
               (lake.across() / 2.0f + 3.0f) * std::sqrt(Roll(seed, roll, 1))));
    if (!Floats(terrain, middle) ||
        std::ranges::any_of(patches, [middle](Vector2 other) {
          return Vector2Distance(middle, other) < kPatchesApart;
        })) {
      continue;
    }
    patches.push_back(middle);
    const uint32_t own = Hash(seed, roll, 2);
    const int most = kPatch / 2 + static_cast<int>(kPatch * Roll(own, 0, 0));
    for (int i = 0; i < most && static_cast<int>(lilies.size()) < count; ++i) {
      const float share = Roll(own, i, 1);
      const float radius =
          std::lerp(given.smallest(), given.largest(), share * share) / 2.0f;
      const Vector2 at = Vector2Add(
          middle,
          Toward(2.4f * static_cast<float>(i) + Roll(own, i, 2),
                 0.72f * given.largest() * std::sqrt(static_cast<float>(i)) *
                     (0.7f + 0.5f * Roll(own, i, 3))));
      if (!Floats(terrain, at) ||
          std::ranges::any_of(lilies, [at, radius](const Lily& other) {
            return Vector2Distance(at, other.home) <
                   0.9f * (radius + other.radius);
          })) {
        continue;
      }
      const auto pick = [&](const auto& colors, int salt) {
        const int last = colors.size() - 1;
        return GetColor(colors[std::min(
            static_cast<int>(Roll(own, i, salt) * colors.size()), last)]);
      };
      Lily lily{.home = at,
                .radius = radius,
                .yaw = kTurn * Roll(own, i, 4),
                .color = ColorBrightness(pick(given.colors(), 5),
                                         0.2f * Roll(own, i, 6) - 0.1f)};
      if (!given.petals().empty() && Roll(own, i, 7) < given.blooming()) {
        lily.bloom = pick(given.petals(), 8);
      }
      lilies.push_back(lily);
    }
  }
  return lilies;
}

Lilies::Lilies(const Terrain& terrain, const world::Lake& lake,
               const Look& look, Shader shader)
    : sea_(look.sea) {
  int faces = 0;
  for (const Lily& lily : PlaceLilies(terrain, lake)) {
    pads_.push_back({.lily = lily, .at = lily.home, .phase = 7.0f * lily.yaw});
    faces += kPadFaces + (lily.bloom ? kBloomFaces : 0);
  }
  if (faces == 0) {
    return;
  }
  Mesh mesh{};
  mesh.vertexCount = 3 * faces;
  mesh.triangleCount = faces;
  mesh.vertices =
      static_cast<float*>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
  mesh.normals =
      static_cast<float*>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
  mesh.colors = static_cast<unsigned char*>(MemAlloc(mesh.vertexCount * 4));
  UploadMesh(&mesh, true);
  model_ = LoadModelFromMesh(mesh);
  model_.materials[0].shader = shader;
}

Lilies::~Lilies() {
  if (!pads_.empty()) {
    UnloadModel(model_);
  }
}

void Lilies::Update(float seconds, float now, const Terrain& terrain,
                    Vector3 eye, const std::vector<Figure>& figures,
                    std::span<const Ripple> ripples) {
  positions_.clear();
  normals_.clear();
  colors_.clear();
  for (Pad& pad : pads_) {
    if (Vector2Distance(pad.at, {eye.x, eye.z}) < kSeen) {
      Move(pad, seconds, now, figures, ripples);
      Add(pad, now, terrain);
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

void Lilies::Move(Pad& pad, float seconds, float now,
                  const std::vector<Figure>& figures,
                  std::span<const Ripple> ripples) const {
  for (const Figure& figure : figures) {
    const Vector2 off =
        Vector2Subtract(pad.at, {figure.position.x, figure.position.z});
    const float reach = kReach + pad.lily.radius;
    const float away = std::max(Vector2Length(off), 0.01f);
    if (away < reach && figure.position.y < Terrain::kSeaLevel) {
      const float push = kPush * (1.0f - 0.5f * away / reach);
      pad.speed = Vector2Scale(off, push / away);
      pad.spin = off.x > 0.0f ? 0.8f : -0.8f;
      pad.rocked = 1.0f;
    }
  }
  for (const Ripple& ripple : ripples) {
    const float age = now - ripple.born;
    const float left = 1.0f - age / (Wake::kLife * ripple.strength);
    const float edge =
        Vector2Distance(pad.at, {ripple.x, ripple.z}) - Wake::kSpeed * age;
    if (left > 0.0f && std::abs(edge) < pad.lily.radius) {
      pad.rocked = std::max(pad.rocked, 0.8f * ripple.strength * left);
    }
  }
  const Vector2 back = Vector2Subtract(pad.lily.home, pad.at);
  pad.speed = Vector2Add(Vector2Scale(pad.speed, std::exp(-kDrag * seconds)),
                         Vector2Scale(back, kHomeward * seconds));
  pad.at = Vector2Add(pad.at, Vector2Scale(pad.speed, seconds));
  pad.spin *= std::exp(-kDrag * seconds);
  pad.lily.yaw += pad.spin * seconds;
  pad.rocked *= std::exp(-kCalm * seconds);
}

void Lilies::Add(const Pad& pad, float now, const Terrain& terrain) {
  const Lily& lily = pad.lily;
  const Vector2 at =
      Vector2Add(pad.at, {0.04f * std::sin(0.5f * now + pad.phase),
                          0.04f * std::cos(0.37f * now + 2.0f * pad.phase)});
  const Vector3 water = WaterAt(terrain, sea_, at.x, at.y, now);
  // As the waves under it lean, and as it rocks.
  const float rock = 0.16f * pad.rocked * std::sin(5.0f * now + pad.phase);
  const float lean_x = water.x + rock * std::cos(pad.phase);
  const float lean_z = water.z + rock * std::sin(pad.phase);
  // Overlapping pads lie at different heights.
  const float y = Terrain::kSeaLevel + water.y + kAfloat +
                  0.012f * (0.5f + 0.5f * std::sin(3.0f * pad.phase));
  const auto place = [&](Vector3 p) {
    const Vector2 turned = Vector2Rotate({p.x, p.z}, lily.yaw);
    return Vector3{at.x + turned.x,
                   y + p.y + lean_x * turned.x + lean_z * turned.y,
                   at.y + turned.y};
  };
  const auto face = [&](Vector3 a, Vector3 b, Vector3 c, Color color) {
    const std::array<Vector3, 3> corners = {place(a), place(b), place(c)};
    const Vector3 normal = FaceNormal(corners[0], corners[1], corners[2]);
    for (const Vector3& corner : corners) {
      positions_.insert(positions_.end(), {corner.x, corner.y, corner.z});
      normals_.insert(normals_.end(), {normal.x, normal.y, normal.z});
      colors_.insert(colors_.end(), {color.r, color.g, color.b, 255});
    }
  };
  // Round from one side of its notch to the other.
  constexpr float kNotch = 0.5f;
  const auto rim = [&](int i) {
    const float turn = kNotch / 2.0f + (kTurn - kNotch) *
                                           static_cast<float>(i) /
                                           static_cast<float>(kSides);
    const float out =
        lily.radius * (1.0f + 0.05f * std::sin(5.0f * turn + pad.phase));
    return Vector3{out * std::cos(turn),
                   0.012f + 0.012f * std::sin(3.0f * turn + pad.phase),
                   out * std::sin(turn)};
  };
  const Vector3 middle{0.12f * lily.radius, 0.0f, 0.0f};
  const Color under = ColorBrightness(lily.color, -0.35f);
  for (int i = 0; i < kSides; ++i) {
    const Vector3 a = rim(i);
    const Vector3 b = rim(i + 1);
    const Vector3 low{0.0f, -kRim, 0.0f};
    face(middle, b, a, ColorBrightness(lily.color, i % 2 == 0 ? 0.0f : 0.07f));
    face(a, b, Vector3Add(b, low), under);
    face(a, Vector3Add(b, low), Vector3Add(a, low), under);
  }
  if (!lily.bloom) {
    return;
  }
  const float size = std::clamp(0.6f * lily.radius, 0.1f, 0.2f);
  const Vector3 heart{0.35f * lily.radius, 0.02f, 0.25f * lily.radius};
  const auto petals = [&](int count, float from, float out, float up,
                          Color color) {
    for (int i = 0; i < count; ++i) {
      const float turn =
          from + kTurn * static_cast<float>(i) / static_cast<float>(count);
      const float half = 0.5f * kTurn / static_cast<float>(count);
      const auto corner = [&](float around, float away, float high) {
        return Vector3Add(heart, {size * away * std::cos(around), size * high,
                                  size * away * std::sin(around)});
      };
      const Vector3 root = corner(turn, 0.1f, 0.0f);
      const Vector3 tip = corner(turn, out, up);
      const Vector3 left = corner(turn - half, 0.6f * out, 0.45f * up);
      const Vector3 right = corner(turn + half, 0.6f * out, 0.45f * up);
      const Color shade = ColorBrightness(color, -0.12f);
      face(root, tip, left, color);
      face(root, right, tip, shade);
      face(root, left, tip, shade);
      face(root, tip, right, shade);
    }
  };
  petals(kOuterPetals, 0.0f, 1.35f, 0.5f, *lily.bloom);
  petals(kInnerPetals, 0.4f, 0.8f, 0.95f, ColorBrightness(*lily.bloom, 0.25f));
  for (int i = 0; i < 5; ++i) {
    const auto corner = [&](int k) {
      const float turn = kTurn * static_cast<float>(k) / 5.0f;
      return Vector3Add(heart, {0.28f * size * std::cos(turn), 0.3f * size,
                                0.28f * size * std::sin(turn)});
    };
    face(Vector3Add(heart, {0.0f, 0.62f * size, 0.0f}), corner(i + 1),
         corner(i), kHeart);
  }
}

void Lilies::Draw() const {
  Mesh shown = model_.meshes[0];
  shown.vertexCount = shown_;
  shown.triangleCount = shown_ / 3;
  DrawMesh(shown, model_.materials[0], MatrixIdentity());
}

}  // namespace nanommo
