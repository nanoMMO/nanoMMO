#include "client/scenery/towers.h"

#include <cmath>
#include <vector>

namespace nanommo {

namespace {

// In meters, six in all, as tall as the kind's look.
constexpr Vector3 kBase{2.8f, 0.5f, 2.8f};
constexpr Vector3 kShaft{2.0f, 3.9f, 2.0f};
constexpr Vector3 kCap{2.5f, 0.5f, 2.5f};
constexpr Vector3 kTop{1.3f, 1.1f, 1.3f};
constexpr float kSunk = 0.1f;
constexpr Vector3 kMerlon{0.7f, 0.55f, 0.7f};
// A banner on each side, from under the cap.
constexpr Vector3 kBanner{1.05f, 2.5f, 0.06f};
constexpr Vector3 kRod{1.4f, 0.1f, 0.12f};
// In meters up a fallen tower.
constexpr float kStump = 1.0f;

constexpr Color kIron{52, 48, 50, 255};

Color Lighter(Color color) { return ColorBrightness(color, 0.18f); }

Color Fallen(Color color) {
  return {static_cast<unsigned char>(color.r * 0.55f),
          static_cast<unsigned char>(color.g * 0.55f),
          static_cast<unsigned char>(color.b * 0.55f), 255};
}

}  // namespace

std::vector<Cube> TowerCubes(const Figure& figure, Color rock, float cut) {
  const Vector3& at = figure.position;
  const float base = at.y + kBase.y / 2 - kSunk;
  const float shaft = at.y + kBase.y - kSunk;
  std::vector<Cube> cubes = {{.position = {at.x, base, at.z},
                              .size = kBase,
                              .color = rock,
                              .stone = cut}};
  if (figure.to == protocol::MOTION_DEAD) {
    const Color stone = Fallen(figure.color);
    cubes.push_back({.position = {at.x, shaft + kStump / 2, at.z},
                     .size = {kShaft.x, kStump, kShaft.z},
                     .color = stone,
                     .stone = cut});
    for (const float side : {-1.0f, 1.0f}) {
      cubes.push_back(
          {.position = {at.x + side * kBase.x * 0.7f, at.y + kCap.y / 2 - kSunk,
                        at.z - side * kBase.z * 0.4f},
           .size = {kCap.x * 0.45f, kCap.y, kCap.z * 0.45f},
           .color = Fallen(rock),
           .stone = cut});
    }
    return cubes;
  }
  const float cap = shaft + kShaft.y + kCap.y / 2;
  cubes.push_back({.position = {at.x, shaft + kShaft.y / 2, at.z},
                   .size = kShaft,
                   .color = Lighter(rock),
                   .stone = cut});
  const float rod = shaft + kShaft.y - 0.25f;
  for (int side = 0; side < 4; ++side) {
    const float yaw = 90.0f * static_cast<float>(side);
    const float out_x = std::sin(yaw * DEG2RAD);
    const float out_z = std::cos(yaw * DEG2RAD);
    const auto hung = [&](Vector3 size, float y, Color color) {
      const float out = kShaft.x / 2 + size.z / 2;
      cubes.push_back({.position = {at.x + out * out_x, y, at.z + out * out_z},
                       .size = size,
                       .color = color,
                       .yaw = yaw});
    };
    hung(kRod, rod, kIron);
    hung(kBanner, rod - kBanner.y / 2, figure.color);
    const float corner = (kCap.x - kMerlon.x) / 2;
    cubes.push_back({.position = {at.x + corner * (out_x + out_z),
                                  cap + kCap.y / 2 + kMerlon.y / 2,
                                  at.z + corner * (out_z - out_x)},
                     .size = kMerlon,
                     .color = rock,
                     .stone = cut});
  }
  cubes.push_back({.position = {at.x, cap, at.z},
                   .size = kCap,
                   .color = rock,
                   .stone = cut});
  cubes.push_back({.position = {at.x, cap + kCap.y / 2 + kTop.y / 2, at.z},
                   .size = kTop,
                   .color = figure.color,
                   .shape = Shape::kSpire});
  return cubes;
}

}  // namespace nanommo
