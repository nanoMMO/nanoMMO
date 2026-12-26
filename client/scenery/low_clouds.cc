#include "client/scenery/low_clouds.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/glsl.h"
#include "client/render/shared_mesh.h"
#include "client/render/triangles.h"
#include "client/scenery/shapes.h"

namespace nanommo {

namespace {

// Dome with a flat foot.
void AddDome(SharedMesh& mesh, Vector3 at, float wide, float tall) {
  constexpr int kRound = 16;
  constexpr int kRings = 5;
  // Turns the shade of the looks in style.glsl to the side away from the sun,
  // where the view from above shows it.
  constexpr float kFlat = 0.5f;
  constexpr float kDown = 0.3f;
  std::vector<int> below;
  for (int r = 0; r <= kRings; ++r) {
    // From a little under the widest ring.
    const float up =
        PI / 2.0f * std::lerp(-0.22f, 1.0f, static_cast<float>(r) / kRings);
    std::vector<int> ring;
    for (int k = 0; k < kRound; ++k) {
      const float turn =
          2.0f * PI * (static_cast<float>(k) + 0.5f * (r % 2)) / kRound;
      const Vector3 out{std::cos(up) * std::cos(turn), std::sin(up),
                        std::cos(up) * std::sin(turn)};
      ring.push_back(mesh.Add(
          Vector3Add(at, {wide * out.x, tall * out.y, wide * out.z}),
          Vector3Normalize({out.x, kFlat * out.y - kDown, out.z}), WHITE));
    }
    for (int k = 0; !below.empty() && k < kRound; ++k) {
      const int next = (k + 1) % kRound;
      if (r % 2 == 1) {
        mesh.Face(below[k], ring[k], below[next]);
        mesh.Face(below[next], ring[k], ring[next]);
      } else {
        mesh.Face(below[k], ring[k], ring[next]);
        mesh.Face(below[k], ring[next], below[next]);
      }
    }
    below = std::move(ring);
  }
}

void Set(Shader shader, const char* name, const std::array<float, 3>& value) {
  SetShaderValue(shader, GetShaderLocation(shader, name), value.data(),
                 SHADER_UNIFORM_VEC3);
}

void Set(Shader shader, const char* name, float value) {
  SetShaderValue(shader, GetShaderLocation(shader, name), &value,
                 SHADER_UNIFORM_FLOAT);
}

}  // namespace

std::vector<LowClouds::Spot> LowClouds::Spots(const Terrain& terrain) {
  constexpr int kClouds = 9;
  // Meters.
  constexpr float kLowest = 26.0f;
  constexpr float kHighest = 40.0f;
  std::vector<Spot> spots;
  for (int i = 0; i < kClouds; ++i) {
    const uint32_t seed = terrain.seed() * 131u + static_cast<uint32_t>(i);
    const auto roll = [seed](int die, float low, float high) {
      return std::lerp(low, high, Roll(seed, die, 11));
    };
    Spot spot{.length = roll(0, 45.0f, 105.0f), .seed = seed};
    const float turn =
        2.0f * PI * (static_cast<float>(i) + roll(1, -0.3f, 0.3f)) / kClouds;
    const float away =
        kClear + kDrift + 0.6f * spot.length + roll(2, 0.0f, 70.0f);
    const Place at = terrain.InWorld(
        {.x = away * std::cos(turn), .z = away * std::sin(turn)});
    spot.at = {at.x, roll(3, kLowest, kHighest), at.z};
    // Near the way of Sky::kWind.
    const float lies = 0.38f + roll(4, -0.5f, 0.5f);
    spot.along = {std::cos(lies), std::sin(lies)};
    spots.push_back(spot);
  }
  return spots;
}

LowClouds::LowClouds(const Terrain& terrain)
    : shader_(LoadGlslFiles("clouds.vert", "clouds.frag")) {
  for (const Spot& spot : Spots(terrain)) {
    const uint32_t seed = spot.seed;
    const float length = spot.length;
    const auto roll = [seed](int die, float low, float high) {
      return std::lerp(low, high, Roll(seed, die, 11));
    };
    Cloud cloud{.spot = spot, .phase = 2.0f * PI * roll(5, 0.0f, 1.0f)};
    SharedMesh mesh;
    const int domes = 5 + static_cast<int>(length / 7.0f);
    const float bend = roll(6, -0.16f, 0.16f);
    for (int k = 0; k < domes; ++k) {
      const auto dice = [seed, k](int die, float low, float high) {
        return std::lerp(low, high, Roll(seed + 1, 8 * k + die, 13));
      };
      const float share = 2.0f * (static_cast<float>(k) + dice(0, 0.2f, 0.8f)) /
                              static_cast<float>(domes) -
                          1.0f;
      const float middle = 1.0f - 0.75f * share * share;
      const float wide = length * middle * dice(1, 0.09f, 0.17f);
      const float x = 0.5f * length * share;
      const float z = length * (bend * (share * share - 0.4f) +
                                0.13f * middle * dice(2, -1.0f, 1.0f));
      AddDome(mesh,
              {x * cloud.spot.along.x - z * cloud.spot.along.y, 0.0f,
               x * cloud.spot.along.y + z * cloud.spot.along.x},
              wide, wide * dice(3, 0.42f, 0.7f));
    }
    cloud.model = LoadModelFromMesh(mesh.Upload());
    cloud.model.materials[0].shader = shader_;
    FreeCopies(&cloud.model.meshes[0]);
    clouds_.push_back(cloud);
  }
}

// UnloadModel leaves the shader alone.
LowClouds::~LowClouds() {
  for (const Cloud& cloud : clouds_) {
    UnloadModel(cloud.model);
  }
  UnloadShader(shader_);
}

void LowClouds::Draw(const Camera3D& camera, const Atmosphere& atmosphere,
                     float seconds, float aloft) const {
  if (aloft <= 0.0f) {
    return;
  }
  Set(shader_, "eye",
      {camera.position.x, camera.position.y, camera.position.z});
  Set(shader_, "sun", atmosphere.sun);
  // Dimmer than the clouds of Sky, since their tops face the sun.
  const float thin = std::lerp(0.35f, 0.7f, atmosphere.moon);
  constexpr float kDim = 0.9f;
  std::array<float, 3> color{};
  for (std::size_t i = 0; i < color.size(); ++i) {
    color[i] = kDim * std::lerp(atmosphere.clouds[i], atmosphere.sky[i], thin);
  }
  Set(shader_, "clouds", color);
  Set(shader_, "under", atmosphere.under);
  Set(shader_, "horizon", atmosphere.sky);
  Set(shader_, "fadeNear", 0.25f * atmosphere.fog_far);
  Set(shader_, "fadeFar", atmosphere.fog_far);
  for (const Cloud& cloud : clouds_) {
    if (!territory_.Has(cloud.spot.at.x, cloud.spot.at.z)) {
      continue;
    }
    // Radians a second.
    constexpr float kPace = 0.03f;
    // Smaller around the camera as it passes their height.
    constexpr float kNear = 90.0f;
    constexpr float kRoom = 16.0f;
    const float drift = kDrift * std::sin(kPace * seconds + cloud.phase);
    const Vector3 at{cloud.spot.at.x + drift * cloud.spot.along.x,
                     cloud.spot.at.y,
                     cloud.spot.at.z + drift * cloud.spot.along.y};
    const float away = std::clamp(
        std::hypot(at.x - camera.position.x, at.z - camera.position.z) / kNear,
        0.0f, 1.0f);
    const float over = std::clamp(
        std::abs(camera.position.y - at.y) / kRoom - 0.3f, 0.0f, 1.0f);
    const float size = aloft * std::max(over, away * away);
    if (size > 0.01f) {
      DrawModelEx(cloud.model, at, {0.0f, 1.0f, 0.0f}, 0.0f, {size, size, size},
                  WHITE);
    }
  }
}

}  // namespace nanommo
