#include "client/scenery/flocks.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/render/triangles.h"
#include "client/scenery/shapes.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// In meters.
constexpr float kApart = 9.0f;
constexpr float kFromTrees = 2.5f;
constexpr float kStirring = 90.0f;
constexpr float kOverGround = 0.4f;

// In seconds, and in m/s a second.
constexpr float kAir = 9.0f;
constexpr float kSteer = 9.0f;

constexpr int kMostCorners = 9000;

// It shows from this many spans away.
constexpr float kSeenSpans = 150.0f;

Vector2 Flat(Vector3 at) { return {at.x, at.z}; }

std::vector<Vector2> Homes(const Terrain& terrain, const Survey& survey,
                           std::span<const Planted> planted,
                           const world::Biome& biome, const world::Flyers& kind,
                           uint32_t seed) {
  std::vector<std::pair<float, Vector2>> spots;
  if (!kind.among().empty()) {
    for (const Planted& plant : planted) {
      if (std::ranges::find(kind.among(), biome.plants(plant.plant).name()) !=
          kind.among().end()) {
        spots.emplace_back(plant.dice, Flat(plant.at));
      }
    }
  } else {
    constexpr float kSpacing = 6.0f;
    const float half = terrain.half_size() - 8.0f;
    const auto across = static_cast<int>(2.0f * half / kSpacing);
    for (int j = 0; j < across; ++j) {
      for (int i = 0; i < across; ++i) {
        const auto [x, z] = terrain.InWorld(
            {.x = (static_cast<float>(i) + Roll(seed, i, j)) * kSpacing - half,
             .z = (static_cast<float>(j) + Roll(seed + 1, i, j)) * kSpacing -
                  half});
        const float height = terrain.Height(x, z);
        if (height < kind.lowest() || height > kind.highest()) {
          continue;
        }
        if (kind.startle() > 0.0f &&
            (!survey.Free(x, z) || survey.ToTree(x, z) < kFromTrees)) {
          continue;
        }
        // More of them where people pass.
        spots.emplace_back(
            Roll(seed + 2, i, j) * (3.0f + std::max(survey.ToRoad(x, z), 0.0f)),
            Vector2{x, z});
      }
    }
  }
  std::ranges::sort(spots, {}, &std::pair<float, Vector2>::first);
  std::vector<Vector2> homes;
  const float apart = std::max(kApart, 1.5f * kind.circle());
  for (const auto& [rank, at] : spots) {
    if (homes.size() >= kind.groups()) {
      break;
    }
    if (std::ranges::none_of(homes, [&](Vector2 home) {
          return Vector2Distance(home, at) < apart;
        })) {
      homes.push_back(at);
    }
  }
  return homes;
}

}  // namespace

Flocks::Flocks(const Terrain& terrain, const Survey& survey,
               std::span<const Planted> planted, const world::Biome& biome,
               Shader shader)
    : biome_(biome), shader_(shader) {
  for (int k = 0; k < biome.flyers_size(); ++k) {
    const world::Flyers& kind = biome.flyers(k);
    const uint32_t seed = Hash(terrain.seed() + 6007u, k, 1);
    for (const Vector2 home :
         Homes(terrain, survey, planted, biome, kind, seed)) {
      const auto [x, z] = terrain.Local(home.x, home.y);
      const uint32_t own =
          Hash(seed, static_cast<int32_t>(std::lround(8.0f * x)),
               static_cast<int32_t>(std::lround(8.0f * z)));
      Flock flock{.kind = k,
                  .home = home,
                  .seed = own,
                  .clock = 60.0f * Roll(own, 0, 1)};
      for (uint32_t i = 0; i < kind.count(); ++i) {
        const auto n = static_cast<int>(i);
        const float turn = 2.4f * static_cast<float>(i) + Roll(own, n, 2);
        const float out = 0.9f * std::sqrt(static_cast<float>(i)) *
                          (0.7f + 0.6f * Roll(own, n, 3));
        Vector2 at{home.x + out * std::cos(turn),
                   home.y + out * std::sin(turn)};
        const bool sits = kind.startle() > 0.0f;
        if (sits && !survey.Free(at.x, at.y)) {
          at = home;
        }
        const float ground =
            std::max(terrain.Height(at.x, at.y), Terrain::kSeaLevel);
        const float circle = kind.circle() * (0.6f + 0.4f * Roll(own, n, 4));
        Flyer flyer{
            .at = {at.x, ground, at.y},
            .perch = {at.x, ground, at.y},
            .yaw = kTurn * Roll(own, n, 5),
            .phase = kTurn * Roll(own, n, 6),
            .late = 0.5f * Roll(own, n, 7),
            .size = 0.85f + 0.3f * Roll(own, n, 8),
            .color = ColorOf(
                kind.colors(std::min(
                    static_cast<int>(Roll(own, n, 9) *
                                     static_cast<float>(kind.colors_size())),
                    kind.colors_size() - 1)),
                255),
            .sits = sits};
        if (!sits) {
          flyer.at =
              Vector3Add(flyer.at, {circle * std::cos(flyer.phase), kind.high(),
                                    circle * std::sin(flyer.phase)});
        }
        flock.flyers.push_back(flyer);
      }
      flocks_.push_back(std::move(flock));
    }
  }
}

Flocks::~Flocks() {
  if (model_.meshCount > 0) {
    UnloadModel(model_);
  }
}

void Flocks::Update(float seconds, const Terrain& terrain, Vector3 eye,
                    float dark, const std::vector<Figure>& figures) {
  positions_.clear();
  normals_.clear();
  colors_.clear();
  for (Flock& flock : flocks_) {
    const world::Flyers& kind = biome_.flyers(flock.kind);
    const float away = Vector2Distance(flock.home, Flat(eye));
    if (away > kStirring + 2.0f * kind.circle()) {
      continue;
    }
    // They leave as the light does, or come with the dark.
    const float share = kind.hours() == world::Flyers::DAY     ? 1.0f - dark
                        : kind.hours() == world::Flyers::NIGHT ? dark
                                                               : 1.0f;
    if (share <= 0.02f) {
      continue;
    }
    const bool disturbed =
        kind.startle() > 0.0f &&
        std::ranges::any_of(figures, [&](const Figure& figure) {
          return !figure.monster && !figure.npc &&
                 Vector2Distance(Flat(figure.position), flock.home) <
                     kind.startle();
        });
    Fly(flock, seconds, terrain, disturbed);
    const float seen = std::clamp(kSeenSpans * kind.span(), 26.0f, 120.0f);
    for (const Flyer& flyer : flock.flyers) {
      const float far = Vector3Distance(flyer.at, eye);
      if (far < seen) {
        Add(flyer, kind,
            std::min(share * 1.5f, 1.0f) *
                std::clamp(6.0f * (1.0f - far / seen), 0.0f, 1.0f));
      }
    }
  }
  shown_ = static_cast<int>(positions_.size() / 3);
}

void Flocks::Fly(Flock& flock, float seconds, const Terrain& terrain,
                 bool disturbed) const {
  const world::Flyers& kind = biome_.flyers(flock.kind);
  flock.clock += seconds;
  const bool rises = disturbed && flock.air <= 0.0f;
  flock.air = disturbed ? kAir : std::max(flock.air - seconds, 0.0f);
  const bool butterfly = kind.body() <= 0.0f;
  const bool flies = kind.startle() <= 0.0f || flock.air > 0.0f;
  // Half of the flocks circle the other way.
  const float turn = flock.seed % 2 == 0 ? 1.0f : -1.0f;
  int n = 0;
  for (Flyer& flyer : flock.flyers) {
    ++n;
    if (flyer.sits) {
      if (rises) {
        flyer.late = 0.5f * Roll(flock.seed, n, 7);
      }
      if (!flies) {
        // A hop now and then.
        const float beat = flock.clock * 0.6f + flyer.phase;
        const float hop = std::max(std::sin(beat) - 0.94f, 0.0f) / 0.06f;
        flyer.at.y = flyer.perch.y + 0.35f * kind.span() * hop;
        flyer.yaw += 2.2f * hop * seconds * std::sin(3.0f * beat);
        continue;
      }
      flyer.late -= seconds;
      if (flyer.late > 0.0f) {
        continue;
      }
      flyer.sits = false;
      flyer.way = {std::cos(flyer.yaw), 2.6f, std::sin(flyer.yaw)};
    }
    Vector3 to = flyer.perch;
    float pace = kind.pace();
    if (flies) {
      const float own = 0.75f + 0.5f * Roll(flock.seed, n, 4);
      const float around = turn * flock.clock * kind.pace() / kind.circle() +
                           flyer.phase * 0.35f;
      const float out = kind.circle() * own;
      to = {flock.home.x + out * std::cos(around), 0.0f,
            flock.home.y + out * std::sin(around)};
      const float ground =
          std::max(terrain.Height(to.x, to.z), Terrain::kSeaLevel);
      to.y = ground + kind.high() * own +
             0.12f * kind.high() * std::sin(flock.clock * 0.8f + flyer.phase);
      if (butterfly) {
        to.x +=
            0.7f * kind.circle() * std::sin(2.3f * flock.clock + flyer.phase);
        to.z += 0.7f * kind.circle() *
                std::cos(1.9f * flock.clock + 2.0f * flyer.phase);
        to.y = ground +
               kind.high() *
                   (0.75f + 0.45f * std::sin(3.1f * flock.clock + flyer.phase));
      }
    } else {
      pace = std::min(pace, 0.4f + 1.6f * Vector3Distance(flyer.at, to));
      if (Vector3Distance(flyer.at, to) < 0.12f) {
        flyer.at = to;
        flyer.way = {};
        flyer.sits = true;
        continue;
      }
    }
    const Vector3 wanted =
        Vector3Scale(Vector3Normalize(Vector3Subtract(to, flyer.at)), pace);
    const Vector3 change = Vector3Subtract(wanted, flyer.way);
    const float most = kSteer * seconds * (flies ? 1.0f : 2.5f);
    flyer.way = Vector3Add(
        flyer.way,
        Vector3Scale(
            change,
            std::min(1.0f, most / std::max(Vector3Length(change), 1e-3f))));
    flyer.at = Vector3Add(flyer.at, Vector3Scale(flyer.way, seconds));
    if (flies) {
      flyer.at.y = std::max(
          flyer.at.y,
          std::max(terrain.Height(flyer.at.x, flyer.at.z), Terrain::kSeaLevel) +
              (butterfly ? 0.2f : kOverGround));
    }
    if (Vector2Length(Flat(flyer.way)) > 0.2f) {
      const float yaw = std::atan2(flyer.way.z, flyer.way.x);
      flyer.yaw += std::clamp(std::remainder(yaw - flyer.yaw, kTurn),
                              -7.0f * seconds, 7.0f * seconds);
    }
    // They beat harder uphill and glide in between.
    const float climbs =
        std::clamp(0.5f + 0.5f * flyer.way.y / kind.pace(), 0.2f, 1.0f);
    flyer.beat += kTurn * kind.beat() * seconds * (0.5f + 0.7f * climbs);
  }
}

void Flocks::Add(Vector3 a, Vector3 b, Vector3 c, Color color) {
  if (positions_.size() / 3 + 3 > kMostCorners) {
    return;
  }
  Vector3 normal = FaceNormal(a, b, c);
  // It's drawn from both sides, and lit from above.
  if (normal.y < 0.0f) {
    normal = Vector3Negate(normal);
  }
  for (const Vector3& corner : {a, b, c}) {
    positions_.insert(positions_.end(), {corner.x, corner.y, corner.z});
    normals_.insert(normals_.end(), {normal.x, normal.y, normal.z});
    colors_.insert(colors_.end(), {color.r, color.g, color.b, 255});
  }
}

void Flocks::Add(const Flyer& flyer, const world::Flyers& kind, float scale) {
  const float span = kind.span() * flyer.size * scale;
  const float c = std::cos(flyer.yaw);
  const float s = std::sin(flyer.yaw);
  const float flat = Vector2Length(Flat(flyer.way));
  const float pitch =
      flyer.sits ? 0.25f : 0.7f * std::atan2(flyer.way.y, std::max(flat, 0.5f));
  const float cp = std::cos(pitch);
  const float sp = std::sin(pitch);
  // Ahead, up and right of its middle, in spans.
  const auto place = [&](float ahead, float up, float right) {
    const float a = (ahead * cp - up * sp) * span;
    const float u = (ahead * sp + up * cp) * span;
    const float r = right * span;
    return Vector3{flyer.at.x + a * c - r * s, flyer.at.y + u,
                   flyer.at.z + a * s + r * c};
  };
  const Color dark = Shade(flyer.color, 0.62f);
  if (kind.body() <= 0.0f) {
    const float raised = 0.75f + 0.65f * std::sin(flyer.beat);
    const float out = 0.5f * std::cos(raised);
    const float up = 0.5f * std::sin(raised);
    for (const float side : {-1.0f, 1.0f}) {
      Add(place(0.02f, 0, 0), place(0.42f, up, side * out),
          place(-0.05f, 0.95f * up, side * 0.95f * out), flyer.color);
      Add(place(0.0f, 0, 0), place(-0.08f, 0.8f * up, side * 0.8f * out),
          place(-0.38f, 0.6f * up, side * 0.55f * out),
          Shade(flyer.color, 0.85f));
    }
    Add(place(0.2f, 0.02f, 0), place(-0.22f, 0.0f, 0.025f),
        place(-0.22f, 0.0f, -0.025f), Color{40, 32, 30, 255});
    return;
  }
  const float half = 0.5f * kind.body();
  const float wide = 0.24f * kind.body();
  const float up = flyer.sits ? 0.32f * kind.body() : 0.0f;
  const Vector3 beak = place(half * 1.25f, up + 0.02f, 0);
  const Vector3 back = place(0.12f * half, up + wide, 0);
  const Vector3 belly = place(0.1f * half, up - wide, 0);
  const Vector3 left = place(0.15f * half, up, -wide);
  const Vector3 right = place(0.15f * half, up, wide);
  const Vector3 rump = place(-half * 0.8f, up + 0.2f * wide, 0);
  const Color light = Shade(flyer.color, 1.22f);
  Add(beak, back, right, flyer.color);
  Add(beak, left, back, flyer.color);
  Add(beak, right, belly, light);
  Add(beak, belly, left, light);
  Add(rump, right, back, dark);
  Add(rump, back, left, dark);
  Add(rump, belly, right, light);
  Add(rump, left, belly, light);
  Add(rump, place(-half * 1.5f, up + 0.1f * wide, -0.9f * wide),
      place(-half * 1.5f, up + 0.1f * wide, 0.9f * wide), dark);
  if (flyer.sits) {
    for (const float side : {-1.0f, 1.0f}) {
      Add(place(0.3f * half, up + 0.7f * wide, side * 0.8f * wide),
          place(-0.2f * half, up - 0.3f * wide, side * 1.15f * wide),
          place(-1.2f * half, up + 0.3f * wide, side * 0.4f * wide), dark);
    }
    return;
  }
  const float glide =
      std::clamp(1.0f - 1.6f * flyer.way.y / kind.pace(), 0.0f, 1.0f) *
      std::clamp(0.5f + std::sin(0.13f * flyer.beat + flyer.phase), 0.0f, 1.0f);
  const float flap =
      std::sin(flyer.beat) * (1.0f - 0.85f * glide) * 0.85f + 0.12f;
  const float tip =
      std::sin(flyer.beat - 0.9f) * (1.0f - 0.85f * glide) * 0.95f + 0.05f;
  for (const float side : {-1.0f, 1.0f}) {
    const float elbow_out = wide + 0.24f * std::cos(flap);
    const float elbow_up = 0.24f * std::sin(flap);
    const float tip_out = elbow_out + 0.24f * std::cos(tip);
    const float tip_up = elbow_up + 0.24f * std::sin(tip);
    const Vector3 front = place(0.35f * half, up, side * wide);
    const Vector3 hind = place(-0.4f * half, up, side * wide);
    const Vector3 bend = place(0.5f * half, up + elbow_up, side * elbow_out);
    const Vector3 trail = place(-0.38f * half, up + elbow_up, side * elbow_out);
    const Vector3 end = place(-0.2f * half, up + tip_up, side * tip_out);
    Add(front, bend, trail, flyer.color);
    Add(front, trail, hind, Shade(flyer.color, 0.9f));
    Add(bend, end, trail, dark);
  }
}

void Flocks::Draw() {
  if (model_.meshCount == 0) {
    Mesh mesh{};
    mesh.vertexCount = kMostCorners;
    mesh.triangleCount = mesh.vertexCount / 3;
    mesh.vertices =
        static_cast<float*>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
    mesh.normals =
        static_cast<float*>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
    mesh.colors = static_cast<unsigned char*>(MemAlloc(mesh.vertexCount * 4));
    UploadMesh(&mesh, true);
    model_ = LoadModelFromMesh(mesh);
    model_.materials[0].shader = shader_;
  }
  Mesh shown = model_.meshes[0];
  UpdateMeshBuffer(shown, RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION,
                   positions_.data(),
                   static_cast<int>(positions_.size() * sizeof(float)), 0);
  UpdateMeshBuffer(shown, RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL,
                   normals_.data(),
                   static_cast<int>(normals_.size() * sizeof(float)), 0);
  UpdateMeshBuffer(shown, RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR,
                   colors_.data(), static_cast<int>(colors_.size()), 0);
  shown.vertexCount = shown_;
  shown.triangleCount = shown_ / 3;
  rlDisableBackfaceCulling();
  DrawMesh(shown, model_.materials[0], MatrixIdentity());
  rlEnableBackfaceCulling();
}

}  // namespace nanommo
