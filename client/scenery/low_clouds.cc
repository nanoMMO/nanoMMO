#include "client/scenery/low_clouds.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <raymath.h>

#include "client/render/glsl.h"
#include "client/scenery/cumulus.h"
#include "client/scenery/shapes.h"

namespace nanommo {

namespace {}  // namespace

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
    // Flatter than those over the land, which keeps them under the islands.
    constexpr float kTall = 0.22f;
    Cloud cloud{.spot = spot,
                .phase = 2.0f * PI * Roll(spot.seed, 5, 11),
                .model = LoadModelFromMesh(
                    CumulusMesh(CumulusLobes(spot.seed, kTall)))};
    cloud.model.materials[0].shader = shader_;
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
  uniforms_.Set("eye", camera.position);
  uniforms_.Set("sun", atmosphere.sun);
  uniforms_.Set("clouds", atmosphere.clouds);
  uniforms_.Set("under", atmosphere.under);
  uniforms_.Set("horizon", atmosphere.sky);
  uniforms_.Set("fadeNear", 0.25f * atmosphere.fog_far);
  uniforms_.Set("fadeFar", atmosphere.fog_far);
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
      const float length = size * cloud.spot.length;
      DrawModelEx(cloud.model, at, {0.0f, 1.0f, 0.0f},
                  RAD2DEG * std::atan2(-cloud.spot.along.y, cloud.spot.along.x),
                  {length, length, length}, WHITE);
    }
  }
}

}  // namespace nanommo
