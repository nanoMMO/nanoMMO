#include "client/scenery/underwater.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include <raymath.h>
#include <rlgl.h>

#include "client/scenery/sea.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

// Meters.
constexpr float kSightNear = 1.0f;
constexpr float kSight = 26.0f;

// Per meter down.
constexpr float kDims = 0.1f;

float Luma(const std::array<float, 3>& color) {
  return 0.299f * color[0] + 0.587f * color[1] + 0.114f * color[2];
}

// What the hour does to the inks of an art style, without how dark it is.
std::array<float, 3> HueOfHour(const Atmosphere& air) {
  std::array<float, 3> now = {};
  std::array<float, 3> noon = {};
  for (std::size_t ink = 0; ink < air.inks.size(); ++ink) {
    for (std::size_t i = 0; i < now.size(); ++i) {
      now[i] += air.inks[ink][i];
      noon[i] += air.inks_by_day[ink][i];
    }
  }
  if (Luma(now) <= 0.0f || Luma(noon) <= 0.0f) {
    return {1.0f, 1.0f, 1.0f};
  }
  const float dimmed = Luma(now) / Luma(noon);
  return {now[0] / noon[0] / dimmed, now[1] / noon[1] / dimmed,
          now[2] / noon[2] / dimmed};
}

float Dice(int i, int j, int die) {
  return static_cast<float>(Hash(static_cast<uint32_t>(die), i, j) >> 8) /
         16777216.0f;
}

}  // namespace

float Submerged(const Terrain& terrain, const Liquid& liquid, Vector3 eye,
                float seconds) {
  if (eye.y > Terrain::kSeaLevel + liquid.height ||
      terrain.Height(eye.x, eye.z) > Terrain::kSeaLevel) {
    return 0.0f;
  }
  const float surface =
      Terrain::kSeaLevel + WaterAt(terrain, liquid, eye.x, eye.z, seconds).y;
  return std::max(surface - eye.y, 0.0f);
}

Atmosphere Underwater(Atmosphere air, const Liquid& liquid, float down) {
  const Vector4 deep = ColorNormalize(liquid.deep);
  const Vector4 shallow = ColorNormalize(liquid.shallow);
  const Vector4 tone = Vector4Lerp(deep, shallow, 0.5f);
  const float light =
      std::clamp(1.1f * Luma(air.sky), 0.3f, 1.0f) / (1.0f + kDims * down);
  std::array<float, 3> water = {light * tone.x, light * tone.y, light * tone.z};
  const std::array<float, 3> hue = HueOfHour(air);
  for (std::size_t i = 0; i < water.size(); ++i) {
    water[i] *= hue[i];
  }
  const float value = std::max(Luma(water), 1e-3f);
  const auto tint = [&](std::array<float, 3>& color, float share,
                        float bright) {
    const float as = bright * Luma(color) / value;
    for (std::size_t i = 0; i < color.size(); ++i) {
      color[i] = std::lerp(bright * color[i], as * water[i], share);
    }
  };
  tint(air.ambient, 0.6f, 0.9f);
  tint(air.sunlight, 0.5f, 0.8f);
  tint(air.bounce, 0.8f, 0.5f);
  tint(air.rim, 0.6f, 0.4f);
  for (std::array<float, 3>& ink : air.inks) {
    // Darker inks are darker than the water, and paper is lighter.
    const float as = 0.45f + 1.25f * Luma(ink);
    for (std::size_t i = 0; i < ink.size(); ++i) {
      ink[i] = std::lerp(ink[i], as * water[i], 0.5f);
    }
  }
  const float pale = 0.25f + 0.45f * light;
  for (std::size_t i = 0; i < water.size(); ++i) {
    air.zenith[i] = std::lerp(1.6f * water[i], pale, 0.35f);
  }
  air.sky = water;
  air.fog_near = kSightNear;
  air.fog_far = kSight;
  air.haze = 0.0f;
  air.sea_glow = {};
  air.lamplight = 0.0f;
  air.wetness = 0.0f;
  air.raining = 0.0f;
  air.cloudiness = 0.0f;
  air.rays = 0;
  air.aurora = 0.0f;
  air.rainbow = 0.0f;
  return air;
}

float LightUnder(const Atmosphere& water) {
  const float light = 1.5f * Luma(water.sunlight);
  return std::clamp(light * light, 0.05f, 1.0f);
}

void DrawShafts(const Camera3D& camera, const Atmosphere& water, float clock) {
  constexpr float kApart = 4.5f;
  constexpr int kAround = 3;
  constexpr float kLong = 7.0f;
  // A tone each, from the surface down.
  constexpr std::array<float, 4> kEnds = {0.0f, 0.55f, 0.8f, 1.0f};
  constexpr std::array<float, 3> kTones = {1.0f, 0.6f, 0.3f};
  const std::array<float, 3> from = water.light_from.value_or(water.sun);
  // Refraction at the surface makes them steeper than the sun.
  const Vector3 down = Vector3Normalize(
      {-0.6f * from[0], -std::max(from[1], 0.6f), -0.6f * from[2]});
  const Vector3 eye = camera.position;
  const float strength = 60.0f * LightUnder(water);
  const auto channel = [](float value) {
    return static_cast<unsigned char>(255.0f * std::clamp(value, 0.0f, 1.0f));
  };
  const int middle_x = static_cast<int>(std::floor(eye.x / kApart));
  const int middle_z = static_cast<int>(std::floor(eye.z / kApart));
  rlDisableBackfaceCulling();
  rlBegin(RL_TRIANGLES);
  for (int j = middle_z - kAround; j <= middle_z + kAround; ++j) {
    for (int i = middle_x - kAround; i <= middle_x + kAround; ++i) {
      const Vector3 top = {(static_cast<float>(i) + Dice(i, j, 1)) * kApart,
                           0.0f,
                           (static_cast<float>(j) + Dice(i, j, 2)) * kApart};
      const float away = std::hypot(top.x - eye.x, top.z - eye.z);
      const float swell =
          0.5f + 0.5f * std::sin(0.35f * clock + 6.28f * Dice(i, j, 3));
      const float shown = strength * swell *
                          std::clamp((away - 1.0f) / 2.0f, 0.0f, 1.0f) *
                          std::clamp((13.0f - away) / 4.0f, 0.0f, 1.0f);
      if (shown < 1.0f) {
        continue;
      }
      const Vector3 across = Vector3Normalize(Vector3CrossProduct(
          down,
          Vector3Subtract(Vector3Add(top, Vector3Scale(down, 2.0f)), eye)));
      const float wide = 0.15f + 0.45f * Dice(i, j, 4);
      const float length = kLong * (0.6f + 0.4f * Dice(i, j, 5));
      const auto corner = [&](float share, float side) {
        const float half = wide * (0.6f + 0.7f * share);
        const Vector3 at =
            Vector3Add(Vector3Add(top, Vector3Scale(down, share * length)),
                       Vector3Scale(across, side * half));
        rlVertex3f(at.x, at.y, at.z);
      };
      for (std::size_t part = 0; part < kTones.size(); ++part) {
        rlColor4ub(channel(water.zenith[0]), channel(water.zenith[1]),
                   channel(water.zenith[2]),
                   static_cast<unsigned char>(shown * kTones[part]));
        const float high = kEnds[part];
        const float low = kEnds[part + 1];
        corner(high, -1.0f);
        corner(low, -1.0f);
        corner(low, 1.0f);
        corner(high, -1.0f);
        corner(low, 1.0f);
        corner(high, 1.0f);
      }
    }
  }
  rlEnd();
  rlDrawRenderBatchActive();
  rlEnableBackfaceCulling();
}

}  // namespace nanommo
