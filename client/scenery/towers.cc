#include "client/scenery/towers.h"

#include <vector>

namespace nanommo {

namespace {

// In metres: as tall as the kind's look, six, all told.
constexpr Vector3 kBase{2.8f, 0.5f, 2.8f};
constexpr Vector3 kShaft{2.0f, 3.9f, 2.0f};
constexpr Vector3 kCap{2.5f, 0.5f, 2.5f};
constexpr Vector3 kTop{1.3f, 1.1f, 1.3f};
// Sunk into the ground a bit, so that it sits on a slope too.
constexpr float kSunk = 0.1f;
// A fallen tower's shaft, broken off this far up.
constexpr float kStump = 1.0f;

// Darker, as stones that have fallen into the dust.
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
    // The cap's stones lie where they fell, off the base on two sides.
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
                   .color = figure.color,
                   .stone = cut});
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
