#include "client/scenery/towers.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/triangles.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

// In meters. A round wall in courses of eight stones each, from the foot up,
// with claws on its rim that hold the vortex, see VortexOver().
//
//      ,|     |,     tips
//     //       \\     horns
//    [__|__|__|__]   the rim
//      \_______/     its collar
//      |__|__|_|     the loose courses, with a hoop in the faction's color
//      |_|__|__|
//     [_|__|__|_]    the stump
//   [___|___|____]   the foot
//
struct Course {
  float across = 0.0f;
  float tall = 0.0f;
};
constexpr std::array<Course, 2> kFoot{Course{3.6f, 0.35f}, Course{3.0f, 0.45f}};
constexpr std::array<Course, 2> kStump{Course{2.58f, 0.55f},
                                       Course{2.38f, 0.5f}};
constexpr std::array<Course, 3> kShaft{Course{2.2f, 0.74f}, Course{2.08f, 0.7f},
                                       Course{2.02f, 0.72f}};
constexpr Course kHoop{2.18f, 0.2f};
constexpr Course kCollar{2.42f, 0.28f};
constexpr Course kRim{2.9f, 0.55f};
constexpr float kSunk = 0.1f;

// At each corner. The foot of a horn is on the rim.
constexpr Vector3 kHornSize{0.62f, 1.22f, 0.62f};
constexpr float kHornAt = 1.1f;
constexpr Vector3 kTipSize{kHornHead * kHornSize.x, 1.08f,
                           kHornHead* kHornSize.z};
constexpr Vector3 kCrystal{0.42f, 1.15f, 0.42f};
constexpr float kCrystalGlow = 0.35f;
// A shard in the wall over each of them, half sunk in it.
constexpr Vector3 kShard{0.2f, 0.95f, 0.26f};
constexpr float kShardGlow = 0.8f;
// A banner on each side, from under the hoop.
constexpr Vector3 kCloth{1.0f, 2.1f, 0.06f};
constexpr Vector3 kRod{1.3f, 0.1f, 0.12f};
// Stones left over on a stump, by the eighth of the way round and by how much
// of a course each is.
constexpr std::array<std::pair<int, float>, 4> kLeft{
    {{0, 0.7f}, {1, 0.45f}, {4, 0.6f}, {6, 0.3f}}};
// In percent of the health, by corner.
constexpr std::array<uint32_t, 4> kTips{75, 55, 65, 45};
constexpr std::array<uint32_t, 4> kHorns{35, 0, 25, 0};
constexpr std::array<uint32_t, 4> kCrystals{50, 0, 30, 0};
// In meters off each side of a stone's shape, which starts them apart.
constexpr float kGap = 0.01f;

constexpr Color kIron{52, 48, 50, 255};

template <std::size_t kCount>
constexpr float Tall(const std::array<Course, kCount>& courses) {
  float tall = 0.0f;
  for (const Course& course : courses) {
    tall += course.tall;
  }
  return tall;
}

// Of the lowest stones that come off, over the foot of the tower.
constexpr float kLoose = Tall(kFoot) + Tall(kStump) - kSunk;

Color Lighter(Color color) { return ColorBrightness(color, 0.18f); }

Vector3 Around(float degrees, float out, float y) {
  return {out * std::sin(degrees * DEG2RAD), y,
          out * std::cos(degrees * DEG2RAD)};
}

Cube DiscOf(const Course& course, float foot, Color color) {
  return {.position = {0.0f, foot + course.tall / 2, 0.0f},
          .size = {course.across, course.tall, course.across},
          .color = color,
          .shape = Shape::kDisc};
}

// A stone of a course, in a different shade. The joints of a course are over
// the middles of the stones below.
Cube StoneOf(const Course& course, int nth, int k, float foot, Color color) {
  constexpr float kEighth = 360.0f / kRingStones;
  constexpr uint32_t kSeed = 7300;
  const float turn =
      kEighth * (static_cast<float>(k) + (nth % 2 == 0 ? 0.0f : 0.5f));
  const auto roll = [&](int die) {
    return static_cast<float>(Hash(kSeed + die, nth, k) & 0xffU) / 255.0f;
  };
  // A few are warmer or cooler than the rest, as the stones of a town are.
  constexpr Color kWarm{196, 140, 92, 255};
  constexpr Color kCool{118, 126, 142, 255};
  const float hue = roll(0);
  const Color own = hue < 0.22f   ? ColorLerp(color, kWarm, 0.3f)
                    : hue > 0.78f ? ColorLerp(color, kCool, 0.34f)
                                  : color;
  return {.position =
              Around(turn, kRingMiddle * course.across, foot + course.tall / 2),
          .size = {course.across, course.tall, course.across},
          .color = ColorBrightness(own, 0.34f * (roll(1) - 0.55f)),
          .shape = Shape::kRingStone,
          .yaw = turn};
}

// Relative to the middle of the cube, without its yaw.
std::vector<Vector3> CornersOf(const Cube& cube) {
  const Triangles mesh = MeshOf(cube.shape);
  const Vector3 size = cube.size - Vector3{2 * kGap, 2 * kGap, 2 * kGap};
  std::vector<Vector3> corners;
  for (int i = 0; i < mesh.size(); ++i) {
    for (const Vector3& corner : mesh.Corners(i)) {
      corners.push_back(corner * size);
    }
  }
  return corners;
}

// What stays once a tower has fallen, from the middle of its foot. `broken`
// adds the top that shows then.
std::vector<Cube> StumpOf(Color rock, bool broken) {
  std::vector<Cube> stones;
  float up = -kSunk;
  int nth = 0;
  const auto lay = [&](const Course& course, Color color) {
    for (int k = 0; k < kRingStones; ++k) {
      stones.push_back(StoneOf(course, nth, k, up, color));
    }
    up += course.tall;
    ++nth;
  };
  for (const Course& course : kFoot) {
    lay(course, rock);
  }
  for (const Course& course : kStump) {
    lay(course, Lighter(rock));
  }
  if (!broken) {
    return stones;
  }
  constexpr Course kInside{1.9f, 0.3f};
  stones.push_back(DiscOf(kInside, up - kInside.tall - 0.02f,
                          ColorBrightness(rock, -0.45f)));
  for (const auto& [k, share] : kLeft) {
    const Course course{kShaft[0].across, share * kShaft[0].tall};
    stones.push_back(StoneOf(course, nth, k, up, Lighter(rock)));
  }
  return stones;
}

}  // namespace

std::vector<TowerStone> TowerStones(Color faction, Color rock) {
  std::vector<TowerStone> stones;
  float up = kLoose;
  int nth = static_cast<int>(kFoot.size() + kStump.size());
  const auto lay = [&](const Course& course, Color color) {
    for (int k = 0; k < kRingStones; ++k) {
      stones.push_back({.cube = StoneOf(course, nth, k, up, color)});
    }
    up += course.tall;
    ++nth;
  };
  for (const Course& course : kShaft) {
    lay(course, Lighter(rock));
  }
  const float hung = up - 0.16f;
  stones.push_back({.cube = DiscOf(kHoop, up, faction), .dyed = true});
  up += kHoop.tall;
  stones.push_back({.cube = DiscOf(kCollar, up, rock)});
  up += kCollar.tall;
  const float rim = up;
  lay(kRim, Lighter(rock));
  // Closes the top, a bit lower than the rim.
  constexpr Course kFloor{2.2f, 0.3f};
  stones.push_back(
      {.cube = DiscOf(kFloor, rim + 0.1f, ColorBrightness(rock, -0.3f))});
  stones.push_back({.cube = {.position = {0.0f, up + 0.15f, 0.0f},
                             .size = {0.6f, 1.2f, 0.6f},
                             .color = Lighter(faction),
                             .shape = Shape::kCrystal,
                             .glow = kCrystalGlow},
                    .dyed = true});
  for (int side = 0; side < 4; ++side) {
    const float yaw = 90.0f * static_cast<float>(side);
    const float out = kShaft[0].across / 2 + 0.12f;
    stones.push_back({.cube = {.position = Around(yaw, out, hung),
                               .size = kRod,
                               .color = kIron,
                               .yaw = yaw}});
    stones.push_back({.cube = {.position = Around(yaw, out + kRod.z / 2,
                                                  hung - kCloth.y / 2),
                               .size = kCloth,
                               .color = faction,
                               .shape = Shape::kBanner,
                               .yaw = yaw},
                      .dyed = true});

    const float corner = yaw + 45.0f;
    const float foot = Tall(kFoot) - kSunk;
    stones.push_back(
        {.cube = {.position = Around(corner, 1.5f, foot + kCrystal.y / 4),
                  .size = kCrystal,
                  .color = Lighter(faction),
                  .shape = Shape::kCrystal,
                  .yaw = corner,
                  .glow = kCrystalGlow},
         .dyed = true,
         .health = kCrystals[side]});
    stones.push_back(
        {.cube = {.position = Around(corner, kShaft[1].across / 2 - 0.02f,
                                     kLoose + 0.55f * Tall(kShaft)),
                  .size = kShard,
                  .color = Lighter(faction),
                  .shape = Shape::kCrystal,
                  .yaw = corner,
                  .glow = kShardGlow},
         .dyed = true});
    stones.push_back(
        {.cube = {.position = Around(corner, kHornAt, up + kHornSize.y / 2),
                  .size = kHornSize,
                  .color = rock,
                  .shape = Shape::kHorn,
                  .yaw = corner},
         .health = kHorns[side]});
    stones.push_back(
        {.cube = {.position = Around(corner, kHornAt + kHornOut * kHornSize.z,
                                     up + kHornSize.y + kTipSize.y / 2),
                  .size = kTipSize,
                  .color = faction,
                  .shape = Shape::kTip,
                  .yaw = corner},
         .dyed = true,
         .health = kTips[side]});
  }
  return stones;
}

std::vector<Cube> TowerCubes(const Figure& figure, Color rock) {
  const bool fallen = figure.to == protocol::MOTION_DEAD;
  std::vector<Cube> cubes = StumpOf(rock, fallen);
  if (!fallen) {
    const std::vector<TowerStone> stones = TowerStones(figure.color, rock);
    for (int i = 0; i < std::ssize(stones); ++i) {
      if (std::ranges::none_of(figure.loose, [i](const Loose& loose) {
            return loose.bone == i && !loose.regrown;
          })) {
        cubes.push_back(stones[i].cube);
      }
    }
  }
  for (Cube& cube : cubes) {
    cube.position = cube.position + figure.position;
  }
  return cubes;
}

Placing StoneIn(const Figure& figure, const TowerStone& stone) {
  return {.at = figure.position + stone.cube.position,
          .turn = QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f},
                                          stone.cube.yaw * DEG2RAD)};
}

skills::Fx TowerDust(Color rock) {
  skills::Fx dust;
  dust.set_kind(skills::Fx::PUFFS);
  dust.set_for_ms(300);
  dust.set_stay_ms(1500);
  dust.set_size(3.6f);
  dust.set_count(16);
  for (const float lighter : {0.45f, 0.25f}) {
    dust.add_shades(ColorToInt(ColorBrightness(rock, lighter)));
  }
  return dust;
}

std::vector<Limbs::Part> StonePartsOf(const std::vector<TowerStone>& stones) {
  std::vector<Limbs::Part> parts;
  for (int i = 0; i < std::ssize(stones); ++i) {
    const TowerStone& stone = stones[i];
    parts.push_back({.bone = i,
                     .health = stone.health,
                     .corners = CornersOf(stone.cube),
                     .color = stone.dyed ? WHITE : stone.cube.color,
                     .dyed = stone.dyed});
  }
  return parts;
}

std::vector<std::vector<Vector3>> StumpShapes() {
  std::vector<std::vector<Vector3>> shapes;
  float up = -kSunk;
  const auto stack = [&](const Course& course) {
    const Cube disc = DiscOf(course, up, WHITE);
    std::vector<Vector3> corners = CornersOf(disc);
    for (Vector3& corner : corners) {
      corner.y += disc.position.y;
    }
    up += course.tall;
    shapes.push_back(std::move(corners));
  };
  std::ranges::for_each(kFoot, stack);
  std::ranges::for_each(kStump, stack);
  return shapes;
}

}  // namespace nanommo
