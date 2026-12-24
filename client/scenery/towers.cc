#include "client/scenery/towers.h"

#include <array>
#include <cmath>
#include <vector>

namespace nanommo {

namespace {

// In meters. The claws of a tower hold its vortex, see VortexOver().
constexpr Vector3 kStep{3.6f, 0.35f, 3.6f};
constexpr Vector3 kBase{2.7f, 0.5f, 2.7f};
constexpr float kSunk = 0.1f;
// From the foot up, with a ledge on each.
constexpr std::array<Vector3, 3> kCourses{Vector3{2.15f, 1.3f, 2.15f},
                                          Vector3{1.9f, 1.25f, 1.9f},
                                          Vector3{1.7f, 1.2f, 1.7f}};
constexpr float kLedge = 0.12f;
constexpr Vector3 kCap{2.4f, 0.4f, 2.4f};
// One at each corner of the cap, stone on stone, with how far out each is.
struct Stone {
  Vector3 size;
  float out;
  Shape shape;
};
constexpr std::array<Stone, 3> kClaw{
    Stone{{0.55f, 0.6f, 0.55f}, 1.3f, Shape::kBox},
    Stone{{0.42f, 0.6f, 0.42f}, 1.5f, Shape::kBox},
    Stone{{0.34f, 0.85f, 0.34f}, 1.35f, Shape::kSpire}};
constexpr Vector3 kCrystal{0.42f, 1.15f, 0.42f};
constexpr float kCrystalGlow = 0.35f;
// A banner on each side, from under the cap.
constexpr Vector3 kBanner{0.95f, 2.3f, 0.06f};
constexpr Vector3 kRod{1.3f, 0.1f, 0.12f};
// In meters up a fallen tower.
constexpr float kStump = 1.0f;

constexpr Color kIron{52, 48, 50, 255};

Color Lighter(Color color) { return ColorBrightness(color, 0.18f); }

Color Darker(Color color) { return ColorBrightness(color, -0.15f); }

Color Fallen(Color color) {
  return {static_cast<unsigned char>(color.r * 0.55f),
          static_cast<unsigned char>(color.g * 0.55f),
          static_cast<unsigned char>(color.b * 0.55f), 255};
}

}  // namespace

std::vector<Cube> TowerCubes(const Figure& figure, Color rock, float cut) {
  const Vector3& at = figure.position;
  std::vector<Cube> cubes;
  float up = at.y - kSunk;
  const auto stack = [&](Vector3 size, Color color, Shape shape = Shape::kBox) {
    cubes.push_back({.position = {at.x, up + size.y / 2, at.z},
                     .size = size,
                     .color = color,
                     .shape = shape,
                     .stone = cut});
    up += size.y;
  };
  stack(kStep, Darker(rock), Shape::kDisc);
  stack(kBase, rock);
  if (figure.to == protocol::MOTION_DEAD) {
    stack({kCourses[0].x, kStump, kCourses[0].z}, Fallen(figure.color));
    for (const float side : {-1.0f, 1.0f}) {
      cubes.push_back({.position = {at.x + side * kBase.x * 0.7f,
                                    at.y + kStep.y + kCap.y / 2 - kSunk,
                                    at.z - side * kBase.z * 0.4f},
                       .size = {kCap.x * 0.45f, kCap.y, kCap.z * 0.45f},
                       .color = Fallen(rock),
                       .stone = cut});
    }
    return cubes;
  }
  const float foot = up;
  for (const Vector3& course : kCourses) {
    stack(course, Lighter(rock));
    stack({course.x + 0.16f, kLedge, course.z + 0.16f}, rock);
  }
  const float cap = up;
  stack(kCap, rock);
  for (int side = 0; side < 4; ++side) {
    const float yaw = 90.0f * static_cast<float>(side);
    const auto around = [&](float degrees, float out, float y) {
      return Vector3{at.x + out * std::sin(degrees * DEG2RAD), y,
                     at.z + out * std::cos(degrees * DEG2RAD)};
    };
    const auto hung = [&](Vector3 size, float y, Color color) {
      cubes.push_back(
          {.position = around(yaw, kCourses[1].x / 2 + 0.14f + size.z / 2, y),
           .size = size,
           .color = color,
           .yaw = yaw});
    };
    const float rod = cap - 0.2f;
    hung(kRod, rod, kIron);
    hung(kBanner, rod - kBanner.y / 2, figure.color);

    const float corner = yaw + 45.0f;
    cubes.push_back({.position = around(corner, 1.62f, foot + kCrystal.y / 3),
                     .size = kCrystal,
                     .color = Lighter(figure.color),
                     .shape = Shape::kCrystal,
                     .yaw = corner,
                     .glow = kCrystalGlow});
    float claw = up;
    for (const Stone& stone : kClaw) {
      cubes.push_back(
          {.position = around(corner, stone.out, claw + stone.size.y / 2),
           .size = stone.size,
           .color = stone.shape == Shape::kSpire ? figure.color : rock,
           .shape = stone.shape,
           .stone = stone.shape == Shape::kSpire ? 0.0f : cut,
           .yaw = corner});
      claw += stone.size.y;
    }
  }
  return cubes;
}

}  // namespace nanommo
