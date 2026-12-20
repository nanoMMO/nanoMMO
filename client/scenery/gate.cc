#include "client/scenery/gate.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "client/scenery/atmosphere.h"
#include "common/terrain/lands.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

// Two square steps of cobbles, the upper one smaller, each rising this far
// above the one under it.
constexpr float kLower = 7.2f;
constexpr float kUpper = 4.8f;
constexpr float kStep = 0.12f;

// A cobble's square, with the joint between it and the next, which shows the
// darker stone under them.
constexpr float kCobble = 0.6f;
constexpr float kJoint = 0.07f;

// A pillar at each corner of the lower step, in from its edges by this much,
// of a plinth, a shaft and a capital.
constexpr float kInset = 0.6f;
// Where players are kept from the pillars, which the terrain has.
static_assert(kLower / 2 - kInset == kGatePillars);
constexpr Vector3 kPlinth{0.95f, 0.4f, 0.95f};
constexpr Vector3 kShaft{0.6f, 3.0f, 0.6f};
constexpr Vector3 kCapital{0.9f, 0.3f, 0.9f};
// On each capital, a crystal in the colour of the sky where the gate goes.
constexpr Vector3 kCrystal{0.36f, 0.9f, 0.36f};
// How much light of their own the crystals have, a soft glow by night that
// the day's light all but drowns.
constexpr float kCrystalGlow = 0.45f;

// The platform: a rim of stone, and the sky's colour inside it, a little
// higher, so that it shows.
constexpr float kRim = 0.3f;
constexpr float kPlatform = 0.3f;
constexpr float kInside = 0.36f;

Color Shaded(Color color, float shade) {
  const auto scaled = [shade](unsigned char value) {
    return static_cast<unsigned char>(std::clamp(value * shade, 0.0f, 255.0f));
  };
  return {scaled(color.r), scaled(color.g), scaled(color.b), color.a};
}

float Unit(uint32_t hash) {
  return static_cast<float>(hash & 0xffff) / 65535.0f;
}

// A step, across wide with its top at top, down into the ground to below its
// lowest corner, in dark stone under cobbles of the rock's colour. The
// cobbles that leave is left out, as something else covers them.
void AddStep(std::vector<Cube>& cubes, const Terrain& terrain, Vector3 middle,
             float across, float top, Color rock, auto leave) {
  float lowest = top;
  for (const float dx : {-across / 2, across / 2}) {
    for (const float dz : {-across / 2, across / 2}) {
      lowest = std::min(lowest, terrain.Height(middle.x + dx, middle.z + dz));
    }
  }
  const float depth = top - lowest + 0.3f;
  cubes.push_back({.position = {middle.x, top - 0.04f - depth / 2, middle.z},
                   .size = {across, depth, across},
                   .color = Shaded(rock, 0.55f),
                   .stone = 1.0f});
  const int count = static_cast<int>(std::round(across / kCobble));
  const float cobble = across / static_cast<float>(count);
  for (int j = 0; j < count; ++j) {
    for (int i = 0; i < count; ++i) {
      const float dx = (i + 0.5f) * cobble - across / 2;
      const float dz = (j + 0.5f) * cobble - across / 2;
      if (leave(dx, dz)) {
        continue;
      }
      const uint32_t hash =
          Hash(static_cast<uint32_t>(std::lround(top * 100.0f)), i, j);
      const float rise = 0.015f * Unit(hash >> 16);
      cubes.push_back(
          {.position = {middle.x + dx, top - 0.05f + rise / 2, middle.z + dz},
           .size = {cobble - kJoint, 0.1f + rise, cobble - kJoint},
           .color = Shaded(rock, 0.82f + 0.3f * Unit(hash)),
           .stone = 1.0f});
    }
  }
}

}  // namespace

std::vector<Cube> GateCubes(const Terrain& terrain, int land) {
  std::vector<Cube> cubes;
  for (const Gate& gate : Gates()) {
    if (gate.land != land) {
      continue;
    }
    const Place& place = gate.place;
    const Color rock = LookOf(land).rock;
    const float ground = terrain.Height(place.x, place.z);
    const Vector3 middle{place.x, ground, place.z};
    const float lower = ground + kStep;
    const float upper = ground + 2 * kStep;
    const float platform = kGateRadius + kRim;
    const std::array<float, 3> sky = LookOf(gate.to).atmosphere.sky;
    const Color there = ColorFromNormalized({sky[0], sky[1], sky[2], 1.0f});
    AddStep(cubes, terrain, middle, kLower, lower, rock,
            [](float dx, float dz) {
              return std::abs(dx) < kUpper / 2 && std::abs(dz) < kUpper / 2;
            });
    AddStep(cubes, terrain, middle, kUpper, upper, rock,
            [platform](float dx, float dz) {
              return std::hypot(dx, dz) < platform;
            });
    for (const float sx : {-1.0f, 1.0f}) {
      for (const float sz : {-1.0f, 1.0f}) {
        const float x = place.x + sx * (kLower / 2 - kInset);
        const float z = place.z + sz * (kLower / 2 - kInset);
        // A cube's position is its middle, so each goes up by half its
        // height.
        cubes.push_back({.position = {x, lower + kPlinth.y / 2, z},
                         .size = kPlinth,
                         .color = Shaded(rock, 0.9f),
                         .stone = 1.0f});
        cubes.push_back({.position = {x, lower + kPlinth.y + kShaft.y / 2, z},
                         .size = kShaft,
                         .color = rock,
                         .stone = 1.0f});
        cubes.push_back(
            {.position = {x, lower + kPlinth.y + kShaft.y + kCapital.y / 2, z},
             .size = kCapital,
             .color = Shaded(rock, 0.9f),
             .stone = 1.0f});
        cubes.push_back({.position = {x,
                                      lower + kPlinth.y + kShaft.y +
                                          kCapital.y + kCrystal.y / 2,
                                      z},
                         .size = kCrystal,
                         .color = Shaded(there, 1.25f),
                         .shape = Shape::kCrystal,
                         .drifts = true,
                         .glow = kCrystalGlow});
      }
    }
    const float across = 2 * platform;
    cubes.push_back({.position = {place.x, upper - 0.1f, place.z},
                     .size = {across, kPlatform, across},
                     .color = rock,
                     .shape = Shape::kDisc});
    cubes.push_back({.position = {place.x, upper - 0.1f, place.z},
                     .size = {2 * kGateRadius, kInside, 2 * kGateRadius},
                     .color = there,
                     .shape = Shape::kDisc});
  }
  return cubes;
}

}  // namespace nanommo
