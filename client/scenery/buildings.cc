#include "client/scenery/buildings.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include "common/content/buildings.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kDegree = kPi / 180.0f;

// The stone of a house's plinth and steps, and of what's dark through a
// tower's slits.
constexpr Color kFootings = {138, 130, 118, 255};
constexpr Color kRope = {150, 128, 92, 255};
constexpr Color kIron = {58, 54, 52, 255};

// The frame of a building's wall, a quarter turn at a time clockwise from its
// front, with its origin on the wall's face, at the floor.
Frame Wall(const Placed& placed, float yaw, int quarter, float out) {
  const Frame turned = FrameAt(placed.frame.origin,
                               yaw + kPi / 2.0f * static_cast<float>(quarter));
  return FrameAt(turned.At(0.0f, 0.0f, out),
                 yaw + kPi / 2.0f * static_cast<float>(quarter));
}

float YawOf(const Placed& placed) {
  return std::atan2(placed.frame.right.z, placed.frame.right.x);
}

// A ring's block between two angles, from `inner` to `outer` metres from the
// middle and from `low` to `high` up, its sides straight between corners.
void AddSector(std::vector<Face>& faces, const Frame& frame, float from,
               float to, float inner, float outer, float low, float high,
               Color sides, Color top) {
  const auto ring = [&](float y) {
    return std::vector<Vector3>{
        frame.At(inner * std::cos(from), y, inner * std::sin(from)),
        frame.At(outer * std::cos(from), y, outer * std::sin(from)),
        frame.At(outer * std::cos(to), y, outer * std::sin(to)),
        frame.At(inner * std::cos(to), y, inner * std::sin(to))};
  };
  AddSolid(faces, ring(low), ring(high), sides, top);
}

// A small round thing, such as an apple, as eight faces.
void AddKnob(std::vector<Face>& faces, Vector3 at, float radius, Color color) {
  const std::array<Vector3, 6> tips = {
      Vector3{at.x + radius, at.y, at.z}, Vector3{at.x - radius, at.y, at.z},
      Vector3{at.x, at.y + radius, at.z}, Vector3{at.x, at.y - radius, at.z},
      Vector3{at.x, at.y, at.z + radius}, Vector3{at.x, at.y, at.z - radius}};
  for (const int x : {0, 1}) {
    for (const int y : {2, 3}) {
      for (const int z : {4, 5}) {
        AddFacing(faces, tips[x], tips[y], tips[z], at,
                  Shade(color, y == 2 ? 1.06f : 0.86f));
      }
    }
  }
}

// A thin board between corners that face both ways, such as cloth.
void AddSheet(std::vector<Face>& faces, const std::vector<Vector3>& corners,
              Vector3 across, Color color) {
  std::vector<Vector3> back;
  back.reserve(corners.size());
  for (const Vector3& corner : corners) {
    back.push_back(Vector3Add(corner, across));
  }
  AddSolid(faces, corners, back, color, color);
}

// A window of the wall's, its middle `x` along it and its foot `y` up, with
// a frame, a cross of bars, a sill and two shutters open beside it.
void AddWindow(std::vector<Face>& faces, const Frame& wall, float x, float y,
               float wide, float tall, Color glass, Color frame,
               Color shutters) {
  const float half = wide / 2.0f;
  AddBox(faces, wall, {x - half, y, -0.03f}, {x + half, y + tall, 0.02f},
         glass);
  constexpr float kBar = 0.07f;
  AddBox(faces, wall, {x - half - kBar, y - kBar, -0.02f},
         {x + half + kBar, y, 0.07f}, frame);
  AddBox(faces, wall, {x - half - kBar, y + tall, -0.02f},
         {x + half + kBar, y + tall + kBar, 0.07f}, frame);
  AddBox(faces, wall, {x - half - kBar, y, -0.02f}, {x - half, y + tall, 0.07f},
         frame);
  AddBox(faces, wall, {x + half, y, -0.02f}, {x + half + kBar, y + tall, 0.07f},
         frame);
  AddBox(faces, wall, {x - 0.025f, y, -0.02f}, {x + 0.025f, y + tall, 0.05f},
         frame);
  AddBox(faces, wall, {x - half, y + 0.55f * tall - 0.025f, -0.02f},
         {x + half, y + 0.55f * tall + 0.025f, 0.05f}, frame);
  // The sill stands out further, to shed the rain.
  AddBox(faces, wall, {x - half - 0.12f, y - kBar - 0.06f, -0.02f},
         {x + half + 0.12f, y - kBar, 0.16f}, Shade(frame, 1.1f));
  for (const float side : {-1.0f, 1.0f}) {
    const float inner = x + side * (half + kBar + 0.02f);
    const float outer = inner + side * half * 0.95f;
    AddBox(faces, wall, {std::min(inner, outer), y + 0.02f, 0.02f},
           {std::max(inner, outer), y + tall - 0.02f, 0.07f}, shutters);
  }
}

// A slit in a round wall at the angle, its foot `y` up, `out` from the
// middle, dark, and lit from inside at night.
void AddSlit(std::vector<Face>& faces, const Frame& frame, float angle,
             float out, float y, float tall, Color glass, Color surround) {
  const Frame facing =
      FrameAt(frame.At(out * std::cos(angle), 0.0f, out * std::sin(angle)),
              std::atan2(frame.right.z, frame.right.x) - angle + kPi / 2.0f);
  AddBox(faces, facing, {-0.2f, y - 0.12f, -0.12f},
         {0.2f, y + tall + 0.12f, 0.02f}, surround);
  AddBox(faces, facing, {-0.08f, y, -0.1f}, {0.08f, y + tall, 0.04f}, glass);
}

// The ground under a building's middle and round it, from which its floor
// is the highest and its foot the lowest.
void Settle(Placed& placed, const Terrain& terrain, bool on_the_street) {
  float highest = -1e9f;
  float lowest = 1e9f;
  for (int i = -2; i <= 2; ++i) {
    for (int j = -2; j <= 2; ++j) {
      const Vector3 at =
          placed.frame.At(placed.half_x * static_cast<float>(i) / 2.0f, 0.0f,
                          placed.half_z * static_cast<float>(j) / 2.0f);
      const float height = terrain.Height(at.x, at.z);
      highest = std::max(highest, height);
      lowest = std::min(lowest, height);
    }
  }
  const Vector3 middle = placed.frame.origin;
  const float floor =
      on_the_street ? terrain.Height(middle.x, middle.z) : highest;
  placed.frame.origin.y = floor;
  placed.foot = lowest - floor;
}

// One storey of a house's walls, `w` either side of its middle across and `d`
// to its front and back, from `low` to `high` up, with its windows, and its
// door when it's the ground floor, and its beams or its quoins.
struct Storey {
  float w = 0.0f;
  float d = 0.0f;
  float low = 0.0f;
  float high = 0.0f;
  bool ground = false;
};

void AddStorey(std::vector<Face>& faces, const Placed& placed,
               const Storey& storey, int level) {
  const world::House& house = placed.building.house();
  const Frame& frame = placed.frame;
  const float yaw = YawOf(placed);
  const uint32_t seed = 500u + static_cast<uint32_t>(placed.index);
  const bool timbered = house.timbered();
  const Color walls = ColorOf(house.walls());
  const Color beams =
      timbered ? ColorOf(house.beams(), kWood) : ColorOf(house.beams());
  const Color door = ColorOf(house.door(), kWood);
  const Color glass = ColorOf(house.glass(), kLamplit);
  const float w = storey.w;
  const float d = storey.d;
  const float floor = storey.low;
  const float top = storey.high;
  AddBox(faces, frame, {-w, floor - 0.05f, -d}, {w, top, d}, walls);
  const Frame front = Wall(placed, yaw, 0, d);
  if (storey.ground) {
    // The door, of three planks, in a frame, with a latch.
    const float door_tall = std::min(2.0f, 0.8f * (top - floor));
    for (int plank = 0; plank < 3; ++plank) {
      const float from = -0.48f + 0.32f * static_cast<float>(plank);
      AddBox(faces, front, {from, floor, -0.03f},
             {from + 0.32f, floor + door_tall, 0.04f},
             Shade(door, 0.9f + 0.1f * static_cast<float>(plank % 2)));
    }
    AddBox(faces, front, {0.28f, floor + 0.95f, 0.03f},
           {0.36f, floor + 1.03f, 0.08f}, kIron);
    AddBox(faces, front, {-0.6f, floor + door_tall, -0.02f},
           {0.6f, floor + door_tall + 0.14f, 0.08f}, beams);
    for (const float side : {-1.0f, 1.0f}) {
      AddBox(faces, front, {side * 0.55f - 0.06f, floor, -0.02f},
             {side * 0.55f + 0.06f, floor + door_tall, 0.08f}, beams);
    }
  }
  // The windows, on the ground floor's front shared out either side of the
  // door, across the front of a floor over it, as many across the back, and
  // one on each end.
  const float sill = floor + 0.42f * (top - floor);
  const float window_tall = std::min(1.0f, 0.36f * (top - floor));
  const auto row = [&](const Frame& wall, float from, float to,
                       uint32_t count) {
    if (count == 0) {
      return;
    }
    const float each = (to - from) / static_cast<float>(count);
    const float window_wide = std::min(0.8f, each - 0.75f);
    if (window_wide < 0.3f) {
      return;
    }
    for (uint32_t k = 0; k < count; ++k) {
      const float x = from + each * (static_cast<float>(k) + 0.5f);
      AddWindow(faces, wall, x, sill, window_wide, window_tall, glass, beams,
                door);
    }
  };
  const uint32_t windows = house.windows();
  if (storey.ground) {
    row(front, 0.7f, w - 0.2f, windows / 2);
    row(front, -w + 0.2f, -0.7f, windows - windows / 2);
  } else {
    row(front, -w + 0.2f, w - 0.2f, windows + 1);
  }
  row(Wall(placed, yaw, 2, d), -w + 0.2f, w - 0.2f, windows);
  row(Wall(placed, yaw, 1, w), -d + 0.2f, d - 0.2f, 1);
  row(Wall(placed, yaw, 3, w), -d + 0.2f, d - 0.2f, 1);

  // The beams of a timber frame, standing a little out of the walls, or the
  // quoins of a stone house's corners.
  if (timbered) {
    for (const float x : {-w, w}) {
      for (const float z : {-d, d}) {
        AddBox(faces, frame, {x - 0.11f, floor, z - 0.11f},
               {x + 0.11f, top, z + 0.11f}, beams);
      }
    }
    for (int quarter = 0; quarter < 4; ++quarter) {
      const float half = quarter % 2 == 0 ? w : d;
      const Frame wall = Wall(placed, yaw, quarter, quarter % 2 == 0 ? d : w);
      for (const float y : {floor, top - 0.18f}) {
        AddBox(faces, wall, {-half, y, -0.02f}, {half, y + 0.18f, 0.06f},
               beams);
      }
      // A rail under the windows, braces from the corners up to it, and
      // over a ground floor, braces crossing between the windows.
      const float rail = sill - 0.16f;
      for (const float side : {-1.0f, 1.0f}) {
        const float from = quarter == 0 && storey.ground ? side * 0.62f : 0.0f;
        AddBox(faces, wall, {std::min(from, side * half), rail, -0.02f},
               {std::max(from, side * half), rail + 0.14f, 0.05f}, beams);
        AddBar(
            faces, wall.At(side * (half - 0.1f), floor + 0.15f, 0.02f),
            wall.At(side * (half - 0.25f - 0.8f * (rail - floor)), rail, 0.02f),
            0.06f, beams);
        if (!storey.ground) {
          AddBar(faces, wall.At(side * (half - 0.1f), rail + 0.14f, 0.02f),
                 wall.At(side * (half - 0.2f - 0.5f * (top - rail)),
                         top - 0.18f, 0.02f),
                 0.06f, beams);
        }
      }
    }
  } else {
    for (int quarter = 0; quarter < 4; ++quarter) {
      const float half = quarter % 2 == 0 ? w : d;
      const Frame wall = Wall(placed, yaw, quarter, quarter % 2 == 0 ? d : w);
      constexpr float kCourse = 0.34f;
      const int courses = static_cast<int>((top - floor - 0.1f) / kCourse) + 1;
      for (int course = 0; course < courses; ++course) {
        const float y = floor + kCourse * static_cast<float>(course);
        const float long_way = course % 2 == 0 ? 0.62f : 0.34f;
        const int i = level * 512 + quarter * 64 + course;
        AddBox(faces, wall, {half - long_way, y + 0.02f, -0.01f},
               {half + 0.03f, std::min(y + 0.32f, top), 0.04f},
               Stone(beams, seed, i));
        AddBox(faces, wall, {-half - 0.03f, y + 0.02f, -0.01f},
               {-half + long_way, std::min(y + 0.32f, top), 0.04f},
               Stone(beams, seed, i + 32));
      }
    }
  }
}

void AddHouse(std::vector<Face>& faces, std::vector<Mover>& movers,
              const Placed& placed) {
  const world::House& house = placed.building.house();
  const Frame& frame = placed.frame;
  const uint32_t seed = 500u + static_cast<uint32_t>(placed.index);
  constexpr float kPlinth = 0.25f;
  const float slope = std::tan(house.pitch() * kDegree);
  const float over = house.overhang();
  const Color walls = ColorOf(house.walls());
  const Color beams =
      house.timbered() ? ColorOf(house.beams(), kWood) : ColorOf(house.beams());
  const Color roof = ColorOf(house.roof());
  const Color under = Shade(roof, 0.6f);
  const float tall = house.height();

  // Footings, and a step up to the door.
  const float ground_w = house.width() / 2.0f;
  const float ground_d = house.depth() / 2.0f;
  AddBox(faces, frame,
         {-ground_w - 0.12f, placed.foot - 0.3f, -ground_d - 0.12f},
         {ground_w + 0.12f, kPlinth, ground_d + 0.12f}, kFootings);
  // As many steps up to the door as the ground falls away under it.
  constexpr float kRise = 0.22f;
  constexpr float kTread = 0.34f;
  const int steps = std::max(
      1, static_cast<int>(std::ceil((kPlinth - placed.foot) / kRise)) - 1);
  for (int step = 0; step < steps; ++step) {
    const auto down = static_cast<float>(step);
    AddBox(faces, frame,
           {-0.75f, placed.foot - 0.2f, ground_d + 0.1f + kTread * down},
           {0.75f, kPlinth - 0.06f - kRise * down,
            ground_d + 0.1f + kTread * (down + 1.0f)},
           Stone(kFootings, seed, 700 + step));
  }

  // Each storey over the ground floor juts out past the one under it, on the
  // ends of its joists.
  const int storeys = static_cast<int>(house.storeys());
  float w = ground_w;
  float d = ground_d;
  float top = kPlinth;
  for (int level = 0; level < storeys; ++level) {
    const float jut = level == 0 ? 0.0f : house.jetty();
    w += jut;
    d += jut;
    const float low = top;
    top = level == 0 ? tall : top + tall - kPlinth;
    if (level > 0 && jut > 0.0f) {
      AddBox(faces, frame, {-w + 0.02f, low - 0.16f, -d + 0.02f},
             {w - 0.02f, low + 0.02f, d - 0.02f}, Shade(beams, 0.85f));
    }
    AddStorey(faces, placed,
              {.w = w, .d = d, .low = low, .high = top, .ground = level == 0},
              level);
  }

  // The roof, hipped down to all four sides, or two slopes with a gable at
  // each end, from the eaves, past the walls by the overhang, up to the ridge.
  const float eaves = top - over * slope;
  const float wide = w + over;
  const float deep = d + over;
  float ridge_top = 0.0f;
  if (house.hipped()) {
    const bool along_x = w >= d;
    const float rise = (along_x ? d : w) * slope;
    ridge_top = top + rise;
    const float run = std::abs(w - d);
    const Vector3 inside = frame.At(0.0f, (eaves + ridge_top) / 2.0f, 0.0f);
    const std::array<Vector3, 4> corner = {
        frame.At(-wide, eaves, -deep), frame.At(wide, eaves, -deep),
        frame.At(wide, eaves, deep), frame.At(-wide, eaves, deep)};
    const Vector3 r0 = along_x ? frame.At(-run, ridge_top, 0.0f)
                               : frame.At(0.0f, ridge_top, -run);
    const Vector3 r1 = along_x ? frame.At(run, ridge_top, 0.0f)
                               : frame.At(0.0f, ridge_top, run);
    // Each side to the ridge, which is a point when the house is square.
    const auto side = [&](Vector3 a, Vector3 b, Vector3 c, Vector3 e,
                          float shade) {
      AddFacing(faces, a, b, c, inside, Shade(roof, shade));
      if (Vector3Distance(c, e) > 0.01f) {
        AddFacing(faces, a, c, e, inside, Shade(roof, shade));
      }
    };
    if (along_x) {
      side(corner[3], corner[2], r1, r0, 1.0f);
      side(corner[0], corner[1], r1, r0, 0.94f);
      side(corner[1], corner[2], r1, r1, 0.97f);
      side(corner[3], corner[0], r0, r0, 0.97f);
    } else {
      side(corner[0], corner[3], r1, r0, 1.0f);
      side(corner[1], corner[2], r1, r0, 0.94f);
      side(corner[2], corner[3], r1, r1, 0.97f);
      side(corner[0], corner[1], r0, r0, 0.97f);
    }
    // The fascia along the eaves, and the soffit under them.
    const auto eave = [&](float y) {
      return std::vector<Vector3>{
          frame.At(-wide, y, -deep), frame.At(wide, y, -deep),
          frame.At(wide, y, deep), frame.At(-wide, y, deep)};
    };
    AddSolid(faces, eave(eaves - 0.14f), eave(eaves), under, roof);
    if (Vector3Distance(r0, r1) > 0.01f) {
      AddBar(faces, r0, r1, 0.09f, Shade(roof, 0.75f));
    }
  } else {
    const float rise = d * slope;
    ridge_top = top + rise;
    constexpr float kThick = 0.16f;
    // Each slope in courses of tiles or shingles, every other a little
    // darker, which shows the pitch from afar.
    constexpr int kCourses = 5;
    for (const float side : {-1.0f, 1.0f}) {
      for (int course = 0; course < kCourses; ++course) {
        const float from = static_cast<float>(course) / kCourses;
        const float to = static_cast<float>(course + 1) / kCourses;
        const auto at = [&](float x, float share) {
          return frame.At(x, eaves + (ridge_top - eaves) * share,
                          side * deep * (1.0f - share));
        };
        const std::vector<Vector3> low = {at(-wide, from), at(wide, from),
                                          at(wide, to), at(-wide, to)};
        std::vector<Vector3> high = low;
        for (Vector3& corner : high) {
          corner.y += kThick;
        }
        AddSolid(faces, low, high, under,
                 Shade(roof, (side > 0.0f ? 1.0f : 0.94f) *
                                 (course % 2 == 0 ? 1.0f : 0.9f)));
      }
    }
    AddBar(faces, frame.At(-wide - 0.05f, ridge_top + kThick, 0.0f),
           frame.At(wide + 0.05f, ridge_top + kThick, 0.0f), 0.1f,
           Shade(roof, 0.75f));
    // The gables, in the walls' colour, with barge boards along the roof's
    // ends.
    for (const float side : {-1.0f, 1.0f}) {
      AddFacing(faces, frame.At(side * w, top - 0.01f, -d),
                frame.At(side * w, top - 0.01f, d),
                frame.At(side * w, ridge_top, 0.0f), frame.At(0.0f, top, 0.0f),
                walls);
      if (house.timbered()) {
        AddBox(faces, frame, {side * w - 0.09f, top, -0.09f},
               {side * w + 0.09f, ridge_top - 0.1f, 0.09f}, beams);
        for (const float face : {-1.0f, 1.0f}) {
          AddBar(faces, frame.At(side * w, top + 0.1f, face * (d - 0.15f)),
                 frame.At(side * w, ridge_top - 0.5f, face * 0.25f), 0.06f,
                 beams);
        }
      }
      for (const float face : {-1.0f, 1.0f}) {
        AddBar(
            faces,
            frame.At(side * (wide + 0.04f), eaves + kThick * 0.5f, face * deep),
            frame.At(side * (wide + 0.04f), ridge_top + kThick * 0.5f, 0.0f),
            0.07f, Shade(beams, 0.9f));
      }
    }
  }

  // The chimney, through the back of the roof by one end, with a cap, and
  // smoke from it.
  if (house.chimney() > 0.0f) {
    const float x = w * 0.55f;
    const float z = -d * 0.45f;
    const float chimney_top = ridge_top + house.chimney();
    AddBox(faces, frame, {x - 0.33f, top - 0.4f, z - 0.33f},
           {x + 0.33f, chimney_top, z + 0.33f}, Stone(kFootings, seed, 900));
    AddBox(faces, frame, {x - 0.42f, chimney_top, z - 0.42f},
           {x + 0.42f, chimney_top + 0.12f, z + 0.42f}, Shade(kFootings, 0.8f));
    AddBox(faces, frame, {x - 0.12f, chimney_top + 0.12f, z - 0.12f},
           {x + 0.12f, chimney_top + 0.35f, z + 0.12f}, {150, 92, 64, 255});
    if (house.smoke() != 0) {
      movers.push_back({.kind = Mover::Kind::kSmoke,
                        .at = frame.At(x, chimney_top + 0.4f, z),
                        .cloth = ColorOf(house.smoke()),
                        .phase = 3.1f * static_cast<float>(placed.index)});
    }
  }
}

void AddTower(std::vector<Face>& faces, std::vector<Mover>& movers,
              const Placed& placed) {
  const world::Tower& tower = placed.building.tower();
  const Frame& frame = placed.frame;
  const uint32_t seed = 600u + static_cast<uint32_t>(placed.index);
  const int sides = static_cast<int>(tower.sides());
  const float height = tower.height();
  const float foot = tower.radius();
  const float head = foot * (1.0f - tower.taper());
  const Color stone = ColorOf(tower.stone());
  const Color wood = ColorOf(tower.wood(), kWood);
  const Color roof = ColorOf(tower.roof_color());
  // A face of its shaft looks out of its front, where its door is.
  const float turn = kPi / 2.0f - kPi / static_cast<float>(sides);
  const auto radius = [&](float y) {
    return foot + (head - foot) * std::clamp(y / height, 0.0f, 1.0f);
  };
  // Its shaft in courses of stone, each face of each a little lighter or
  // darker, on a wider footing.
  AddSolid(
      faces,
      Around(frame, {0.0f, placed.foot - 0.4f, 0.0f}, foot * 1.1f, sides, turn),
      Around(frame, {0.0f, 0.45f, 0.0f}, foot * 1.08f, sides, turn),
      Shade(stone, 0.8f), Shade(stone, 0.85f));
  constexpr float kCourse = 0.55f;
  const int courses = std::max(1, static_cast<int>(height / kCourse));
  for (int course = 0; course < courses; ++course) {
    const float low =
        course == 0 ? 0.3f : height * static_cast<float>(course) / courses;
    const float high = height * static_cast<float>(course + 1) / courses;
    const std::vector<Vector3> below =
        Around(frame, {0.0f, low, 0.0f}, radius(low), sides, turn);
    const std::vector<Vector3> above =
        Around(frame, {0.0f, high, 0.0f}, radius(high), sides, turn);
    for (int k = 0; k < sides; ++k) {
      const int next = (k + 1) % sides;
      const float middle =
          turn + 2.0f * kPi * (static_cast<float>(k) + 0.5f) / sides;
      const Vector3 out = {
          std::cos(middle) * frame.right.x + std::sin(middle) * frame.ahead.x,
          0.0f,
          std::cos(middle) * frame.right.z + std::sin(middle) * frame.ahead.z};
      AddPanel(faces, below[k], below[next], above[next], above[k], out,
               Stone(stone, seed, course * 64 + k));
    }
  }
  // A band that flares out under the parapet, and the parapet on it, with
  // merlons round its top.
  const float rim = head * 1.18f;
  AddSolid(faces,
           Around(frame, {0.0f, height - 0.45f, 0.0f}, head, sides, turn),
           Around(frame, {0.0f, height, 0.0f}, rim, sides, turn),
           Shade(stone, 0.9f), Shade(stone, 0.7f));
  constexpr float kThick = 0.3f;
  const uint32_t merlons = tower.merlons();
  const float wall = merlons > 0 ? 0.55f : 1.0f;
  for (int k = 0; k < sides; ++k) {
    const float from = turn + 2.0f * kPi * static_cast<float>(k) / sides;
    const float to = turn + 2.0f * kPi * static_cast<float>(k + 1) / sides;
    AddSector(faces, frame, from, to, rim - kThick, rim, height, height + wall,
              Stone(stone, seed, 3000 + k), Shade(stone, 1.05f));
  }
  for (uint32_t k = 0; k < merlons; ++k) {
    const float middle = 2.0f * kPi * (static_cast<float>(k) + 0.25f) /
                         static_cast<float>(merlons);
    const float half = kPi / static_cast<float>(merlons) * 0.5f;
    AddSector(faces, frame, middle - half, middle + half, rim - kThick,
              rim * std::cos(kPi / static_cast<float>(sides)),
              height + wall - 0.01f, height + wall + 0.6f,
              Stone(stone, seed, 4000 + static_cast<int>(k)),
              Shade(stone, 1.05f));
  }
  // A door at its foot, under a lintel, and slits up its shaft, lit at
  // night.
  const float face = radius(0.0f) * std::cos(kPi / static_cast<float>(sides));
  AddBox(faces, frame, {-0.45f, 0.3f, face - 0.12f},
         {0.45f, 2.1f, face + 0.05f}, Shade(wood, 0.8f));
  AddBox(faces, frame, {-0.62f, 2.1f, face - 0.1f},
         {0.62f, 2.35f, face + 0.08f}, Shade(stone, 1.12f));
  const Color glass = ColorOf(0x221C1AFF, kLamplit);
  const uint32_t slits = tower.slits();
  for (uint32_t k = 0; k < slits; ++k) {
    const float share =
        (static_cast<float>(k) + 0.5f) / static_cast<float>(slits);
    const float y = 2.6f + (height - 3.8f) * share;
    const int side = (static_cast<int>(k) * 3 + 2) % sides;
    const float angle =
        turn + 2.0f * kPi * (static_cast<float>(side) + 0.5f) / sides;
    AddSlit(faces, frame, angle,
            radius(y) * std::cos(kPi / static_cast<float>(sides)), y,
            std::min(0.8f, height * 0.12f), glass, Shade(stone, 1.12f));
  }
  // A cone of a roof on posts over the parapet, with a pennant on a short
  // pole at its tip, or the pennant on a pole in the middle of an open top.
  float pole = height + 3.0f;
  if (tower.roof() > 0.0f) {
    const float eaves = height + 2.3f;
    for (int k = 0; k < 4; ++k) {
      const float angle = kPi / 4.0f + kPi / 2.0f * static_cast<float>(k);
      const float out = rim - kThick / 2.0f;
      AddBar(faces,
             frame.At(out * std::cos(angle), height, out * std::sin(angle)),
             frame.At(out * std::cos(angle), eaves, out * std::sin(angle)),
             0.09f, wood);
    }
    const float reach = rim + tower.overhang();
    AddSolid(faces,
             Around(frame, {0.0f, eaves - 0.15f, 0.0f}, reach, sides, turn),
             Around(frame, {0.0f, eaves, 0.0f}, reach, sides, turn),
             Shade(roof, 0.7f), Shade(roof, 0.7f));
    AddCone(faces, frame, {0.0f, eaves, 0.0f}, reach, tower.roof(), sides, turn,
            roof, Shade(roof, 0.55f));
    pole = eaves + tower.roof() + 0.9f;
    AddBar(faces, frame.At(0.0f, eaves + tower.roof() - 0.3f, 0.0f),
           frame.At(0.0f, pole, 0.0f), 0.04f, wood);
  } else {
    AddBar(faces, frame.At(0.0f, height, 0.0f), frame.At(0.0f, pole, 0.0f),
           0.05f, wood);
  }
  AddKnob(faces, frame.At(0.0f, pole + 0.06f, 0.0f), 0.08f,
          {214, 176, 74, 255});
  if (tower.pennant() != 0) {
    movers.push_back({.kind = Mover::Kind::kCloth,
                      .at = frame.At(0.0f, pole - 0.05f, 0.0f),
                      .fly = 1.4f,
                      .drop = 0.5f,
                      .narrows = 0.92f,
                      .tails = 1,
                      .cloth = ColorOf(tower.pennant()),
                      .phase = 1.7f * static_cast<float>(placed.index)});
  }
}

void AddWell(std::vector<Face>& faces, const Placed& placed) {
  const world::Well& well = placed.building.well();
  const Frame& frame = placed.frame;
  const uint32_t seed = 700u + static_cast<uint32_t>(placed.index);
  const float outer = well.radius();
  const float inner = std::max(outer - 0.26f, outer * 0.6f);
  const float tall = well.height();
  const Color stone = ColorOf(well.stone());
  const Color wood = ColorOf(well.wood(), kWood);
  constexpr int kStones = 12;
  // A dark core, with courses of stones round it, each laid half a stone on
  // from the one under it, and a cap of wider flat stones.
  const Color mortar = Shade(stone, 0.55f);
  for (int k = 0; k < kStones; ++k) {
    const float from = 2.0f * kPi * static_cast<float>(k) / kStones;
    const float to = 2.0f * kPi * static_cast<float>(k + 1) / kStones;
    AddSector(faces, frame, from, to, inner + 0.03f, outer - 0.04f,
              placed.foot - 0.3f, tall, mortar, mortar);
  }
  const int courses = std::max(2, static_cast<int>(std::lround(tall / 0.3f)));
  for (int course = 0; course < courses; ++course) {
    const float low = course == 0 ? placed.foot - 0.3f
                                  : tall * static_cast<float>(course) / courses;
    const float high = tall * static_cast<float>(course + 1) / courses - 0.03f;
    const float offset = course % 2 == 0 ? 0.0f : kPi / kStones;
    for (int k = 0; k < kStones; ++k) {
      const float from = offset + 2.0f * kPi * static_cast<float>(k) / kStones;
      const float to =
          offset + 2.0f * kPi * static_cast<float>(k + 1) / kStones;
      AddSector(faces, frame, from + 0.02f, to - 0.02f, inner, outer, low, high,
                Stone(stone, seed, course * 32 + k),
                Stone(stone, seed, course * 32 + k));
    }
  }
  for (int k = 0; k < kStones - 2; ++k) {
    const float from = 2.0f * kPi * static_cast<float>(k) / (kStones - 2);
    const float to = 2.0f * kPi * static_cast<float>(k + 1) / (kStones - 2);
    AddSector(faces, frame, from + 0.015f, to - 0.015f, inner - 0.04f,
              outer + 0.07f, tall - 0.03f, tall + 0.12f,
              Stone(Shade(stone, 1.08f), seed, 500 + k),
              Stone(Shade(stone, 1.12f), seed, 500 + k));
  }
  // The water, down in it.
  AddSolid(faces,
           Around(frame, {0.0f, tall - 0.6f, 0.0f}, inner, kStones, 0.0f),
           Around(frame, {0.0f, tall - 0.5f, 0.0f}, inner, kStones, 0.0f),
           ColorOf(well.water()), ColorOf(well.water()));
  if (well.roof() <= 0.0f) {
    return;
  }
  // Two posts on the ring, a roof of two slopes over them, and a winch with a
  // crank between them, its rope down to the bucket.
  const float ridge = tall + well.roof();
  const float post = outer - 0.12f;
  for (const float side : {-1.0f, 1.0f}) {
    AddBox(faces, frame, {side * post - 0.08f, tall - 0.1f, -0.08f},
           {side * post + 0.08f, ridge - 0.08f, 0.08f}, wood);
  }
  const float half = outer + 0.35f;
  const float reach = outer * 0.75f + 0.35f;
  const float eaves = tall + well.roof() * 0.62f;
  const Color roof = ColorOf(well.roof_color());
  for (const float side : {-1.0f, 1.0f}) {
    const std::vector<Vector3> low = {frame.At(-half, eaves, side * reach),
                                      frame.At(half, eaves, side * reach),
                                      frame.At(half, ridge, 0.0f),
                                      frame.At(-half, ridge, 0.0f)};
    std::vector<Vector3> high = low;
    for (Vector3& corner : high) {
      corner.y += 0.1f;
    }
    AddSolid(faces, low, high, Shade(roof, 0.6f),
             Shade(roof, side > 0.0f ? 1.0f : 0.93f));
  }
  AddBar(faces, frame.At(-half - 0.04f, ridge + 0.1f, 0.0f),
         frame.At(half + 0.04f, ridge + 0.1f, 0.0f), 0.07f, Shade(roof, 0.75f));
  const float winch = tall + 0.42f * well.roof();
  AddBar(faces, frame.At(-post, winch, 0.0f),
         frame.At(post + 0.3f, winch, 0.0f), 0.07f, wood);
  AddBar(faces, frame.At(post + 0.3f, winch, 0.0f),
         frame.At(post + 0.3f, winch - 0.3f, 0.0f), 0.03f, wood);
  AddBar(faces, frame.At(post + 0.3f, winch - 0.3f, 0.0f),
         frame.At(post + 0.45f, winch - 0.3f, 0.0f), 0.025f, wood);
  const float bucket = tall + 0.2f;
  AddBar(faces, frame.At(0.0f, winch, 0.0f),
         frame.At(0.0f, bucket + 0.4f, 0.0f), 0.015f, kRope);
  const Color pail = ColorOf(well.bucket(), kWood);
  AddSolid(faces, Around(frame, {0.0f, bucket, 0.0f}, 0.15f, 8, 0.0f),
           Around(frame, {0.0f, bucket + 0.3f, 0.0f}, 0.19f, 8, 0.0f), pail,
           Shade(pail, 0.5f));
  for (const float hoop : {0.06f, 0.22f}) {
    AddSolid(faces,
             Around(frame, {0.0f, bucket + hoop, 0.0f}, 0.165f + 0.13f * hoop,
                    8, 0.0f),
             Around(frame, {0.0f, bucket + hoop + 0.04f, 0.0f},
                    0.17f + 0.13f * hoop, 8, 0.0f),
             kIron, kIron, false);
  }
  AddBar(faces, frame.At(-0.18f, bucket + 0.3f, 0.0f),
         frame.At(0.0f, bucket + 0.4f, 0.0f), 0.012f, kIron);
  AddBar(faces, frame.At(0.0f, bucket + 0.4f, 0.0f),
         frame.At(0.18f, bucket + 0.3f, 0.0f), 0.012f, kIron);
}

// Merlons along a line of the frame's, from `from` to `to` across it, `z` out
// of it, from `low` up.
void AddMerlons(std::vector<Face>& faces, const Frame& frame, float from,
                float to, float z, float low, Color stone, uint32_t seed,
                int first) {
  const int count =
      std::max(2, static_cast<int>(std::lround((to - from) / 0.95f)));
  const float each = (to - from) / static_cast<float>(count);
  for (int k = 0; k < count; ++k) {
    const float middle = from + each * (static_cast<float>(k) + 0.5f);
    AddBox(faces, frame, {middle - each * 0.3f, low, z - 0.15f},
           {middle + each * 0.3f, low + 0.6f, z + 0.15f},
           Stone(stone, seed, first + k));
  }
}

void AddGatehouse(std::vector<Face>& faces, std::vector<Mover>& movers,
                  const Placed& placed, float span) {
  const world::Gatehouse& gatehouse = placed.building.gatehouse();
  const Frame& frame = placed.frame;
  const uint32_t seed = 800u + static_cast<uint32_t>(placed.index);
  const float half = span / 2.0f;
  const float tower = gatehouse.tower();
  const float d = gatehouse.depth() / 2.0f;
  const float height = gatehouse.height();
  const float arch = gatehouse.arch();
  const Color stone = ColorOf(gatehouse.stone());
  const float walk = height - 1.0f;
  // The two towers, in courses of stone, on a wider footing.
  for (const float side : {-1.0f, 1.0f}) {
    const float near = side * half;
    const float far = side * (half + tower);
    AddBox(faces, frame,
           {std::min(near, far) - 0.12f, placed.foot - 0.5f, -d - 0.12f},
           {std::max(near, far) + 0.12f, 0.5f, d + 0.12f}, Shade(stone, 0.8f));
    constexpr float kCourse = 0.55f;
    const int courses = std::max(1, static_cast<int>(height / kCourse));
    for (int course = 0; course < courses; ++course) {
      const float low = height * static_cast<float>(course) / courses;
      const float high = height * static_cast<float>(course + 1) / courses;
      const float in = course % 2 == 0 ? 0.0f : 0.025f;
      AddBox(faces, frame, {std::min(near, far) + in, low, -d + in},
             {std::max(near, far) - in, high, d - in},
             Stone(stone, seed, course * 8 + (side > 0.0f ? 1 : 0)),
             Shade(stone, 0.95f));
    }
    // An arrow slit out of each tower's front, lit at night.
    const float middle = side * (half + tower / 2.0f);
    for (const float face : {-1.0f, 1.0f}) {
      AddBox(faces, frame,
             {middle - 0.22f, height * 0.5f - 0.1f, face * d - 0.08f},
             {middle + 0.22f, height * 0.5f + 1.0f, face * d + 0.08f},
             Shade(stone, 1.12f));
      AddBox(faces, frame, {middle - 0.08f, height * 0.5f, face * d - 0.1f},
             {middle + 0.08f, height * 0.5f + 0.8f, face * d + 0.1f},
             ColorOf(0x221C1AFF, kLamplit));
    }
    // A pyramid of a roof on each tower, or merlons round its top.
    if (gatehouse.roof() > 0.0f) {
      const float out = (std::max(tower, gatehouse.depth()) / 2.0f + 0.3f) *
                        std::numbers::sqrt2_v<float>;
      const Color roof = ColorOf(gatehouse.roof_color());
      AddSolid(
          faces,
          Around(frame, {middle, height - 0.15f, 0.0f}, out, 4, kPi / 4.0f),
          Around(frame, {middle, height, 0.0f}, out, 4, kPi / 4.0f),
          Shade(roof, 0.7f), Shade(roof, 0.7f));
      AddCone(faces, frame, {middle, height, 0.0f}, out, gatehouse.roof(), 4,
              kPi / 4.0f, roof, Shade(roof, 0.55f));
      const float tip = height + gatehouse.roof();
      AddBar(faces, frame.At(middle, tip - 0.3f, 0.0f),
             frame.At(middle, tip + 1.0f, 0.0f), 0.04f,
             ColorOf(0x5C4130FF, kWood));
      AddKnob(faces, frame.At(middle, tip + 1.06f, 0.0f), 0.08f,
              {214, 176, 74, 255});
      if (gatehouse.pennant() != 0) {
        movers.push_back(
            {.kind = Mover::Kind::kCloth,
             .at = frame.At(middle, tip + 0.95f, 0.0f),
             .fly = 1.3f,
             .drop = 0.45f,
             .narrows = 0.92f,
             .tails = 1,
             .cloth = ColorOf(gatehouse.pennant()),
             .phase = 1.3f * side + static_cast<float>(placed.index)});
      }
    } else {
      const float from = std::min(near, far);
      const float to = std::max(near, far);
      AddMerlons(faces, frame, from, to, d - 0.15f, height, stone, seed, 100);
      AddMerlons(faces, frame, from, to, -d + 0.15f, height, stone, seed, 120);
    }
  }
  // The arch, round where it's as tall as it's wide, and flatter where it's
  // lower, with the stone over it up to the walkway, and a ring of lighter
  // stones round it on each face.
  const float rise = std::min(half, arch * 0.5f);
  const float spring = arch - rise;
  constexpr int kStones = 9;
  const auto on_arch = [&](int k, float out) {
    const float angle = kPi * static_cast<float>(k) / kStones;
    return Vector2{(half + out) * std::cos(angle),
                   spring + (rise + out) * std::sin(angle)};
  };
  for (int k = 0; k < kStones; ++k) {
    const Vector2 from = on_arch(k, 0.0f);
    const Vector2 to = on_arch(k + 1, 0.0f);
    const auto slab = [&](float z) {
      return std::vector<Vector3>{
          frame.At(from.x, from.y, z), frame.At(to.x, to.y, z),
          frame.At(to.x, walk, z), frame.At(from.x, walk, z)};
    };
    AddSolid(faces, slab(-d), slab(d), Shade(stone, 0.96f),
             Shade(stone, 0.96f));
    for (const float face : {-1.0f, 1.0f}) {
      const float out = k == kStones / 2 ? 0.55f : 0.4f;
      const Vector2 a = on_arch(k, 0.0f);
      const Vector2 b = on_arch(k + 1, 0.0f);
      const Vector2 c = on_arch(k + 1, out);
      const Vector2 e = on_arch(k, out);
      const auto ring = [&](float z) {
        return std::vector<Vector3>{
            frame.At(a.x, a.y, z), frame.At(b.x, b.y, z), frame.At(c.x, c.y, z),
            frame.At(e.x, e.y, z)};
      };
      AddSolid(faces, ring(face * (d - 0.02f)), ring(face * (d + 0.06f)),
               Stone(Shade(stone, 1.1f), seed, 200 + k),
               Stone(Shade(stone, 1.1f), seed, 200 + k));
    }
  }
  // Under the walkway, a band of stone along both faces, and merlons along
  // the walkway's edges.
  for (const float face : {-1.0f, 1.0f}) {
    AddBox(faces, frame, {-half - tower - 0.05f, walk - 0.2f, face * d - 0.08f},
           {half + tower + 0.05f, walk, face * d + 0.08f}, Shade(stone, 1.08f));
    AddBox(faces, frame, {-half, walk, face * d - 0.15f},
           {half, walk + 0.35f, face * d + 0.15f}, Shade(stone, 0.95f));
    AddMerlons(faces, frame, -half, half, face * (d - 0.15f), walk + 0.34f,
               stone, seed, face > 0.0f ? 300 : 320);
  }
  // A window over the arch, where there's room.
  if (walk - arch > 1.3f) {
    const float y = (arch + walk) / 2.0f - 0.35f;
    for (const float face : {-1.0f, 1.0f}) {
      AddBox(faces, frame, {-0.3f, y, face * d - 0.1f},
             {0.3f, y + 0.7f, face * d + 0.1f}, ColorOf(0x221C1AFF, kLamplit));
    }
  }
  // The portcullis, raised, its spikes under the arch.
  if (gatehouse.portcullis() != 0) {
    const Color iron = ColorOf(gatehouse.portcullis());
    const float bottom = arch - std::min(1.1f, 0.45f * arch);
    const auto arch_at = [&](float x) {
      const float share = std::clamp(x / half, -1.0f, 1.0f);
      return spring + rise * std::sqrt(1.0f - share * share);
    };
    const int bars = std::max(3, static_cast<int>(span / 0.32f));
    for (int k = 1; k < bars; ++k) {
      const float x = -half + span * static_cast<float>(k) / bars;
      const float up = arch_at(x);
      if (up > bottom + 0.15f) {
        AddBox(faces, frame, {x - 0.04f, bottom, -0.04f},
               {x + 0.04f, up, 0.04f}, iron);
        AddCone(faces, frame, {x, bottom, 0.0f}, 0.06f, -0.16f, 4, 0.0f, iron,
                iron);
      }
    }
    for (const float rung : {0.25f, 0.65f}) {
      const float y = bottom + rung;
      const float share = (y - spring) / rise;
      const float across =
          share >= 1.0f ? 0.0f
                        : half * std::sqrt(1.0f - std::max(share, 0.0f) *
                                                      std::max(share, 0.0f));
      if (across > 0.1f) {
        AddBox(faces, frame, {-across, y - 0.04f, -0.05f},
               {across, y + 0.04f, 0.05f}, iron);
      }
    }
  }
}

void AddWindmill(std::vector<Face>& faces, std::vector<Mover>& movers,
                 const Placed& placed) {
  const world::Windmill& windmill = placed.building.windmill();
  const Frame& frame = placed.frame;
  const uint32_t seed = 900u + static_cast<uint32_t>(placed.index);
  const int sides = static_cast<int>(windmill.sides());
  const float height = windmill.height();
  const float foot = windmill.radius();
  const float head = foot * (1.0f - windmill.taper());
  const Color body = ColorOf(windmill.body());
  const Color cap = ColorOf(windmill.cap(), kWood);
  const Color wood = ColorOf(windmill.wood(), kWood);
  const float turn = kPi / 2.0f - kPi / static_cast<float>(sides);
  const auto radius = [&](float y) {
    return foot + (head - foot) * std::clamp(y / height, 0.0f, 1.0f);
  };
  // A footing of stone, the tower in bands of plaster, and a cap that turns
  // its sails to the front.
  AddSolid(faces,
           Around(frame, {0.0f, placed.foot - 0.4f, 0.0f}, foot * 1.08f, sides,
                  turn),
           Around(frame, {0.0f, 0.5f, 0.0f}, foot * 1.06f, sides, turn),
           kFootings, Shade(kFootings, 0.9f));
  constexpr int kBands = 6;
  for (int band = 0; band < kBands; ++band) {
    const float low =
        band == 0 ? 0.4f : height * static_cast<float>(band) / kBands;
    const float high = height * static_cast<float>(band + 1) / kBands;
    AddSolid(faces, Around(frame, {0.0f, low, 0.0f}, radius(low), sides, turn),
             Around(frame, {0.0f, high, 0.0f}, radius(high), sides, turn),
             Shade(body, 0.95f + 0.07f * Roll(seed, band, 1)), body, false);
  }
  const float face = foot * std::cos(kPi / static_cast<float>(sides));
  AddBox(faces, frame, {-0.5f, 0.4f, face - 0.15f}, {0.5f, 2.3f, face + 0.05f},
         Shade(wood, 0.85f));
  AddBox(faces, frame, {-0.62f, 2.3f, face - 0.12f},
         {0.62f, 2.45f, face + 0.08f}, wood);
  for (const float side : {1.0f, -1.0f}) {
    const float y = side > 0.0f ? height * 0.55f : height * 0.4f;
    const float out = radius(y) * std::cos(kPi / static_cast<float>(sides));
    const float angle = side > 0.0f ? turn + kPi / static_cast<float>(sides) +
                                          2.0f * kPi / static_cast<float>(sides)
                                    : -kPi / 2.0f;
    AddSlit(faces, frame, angle, out, y, 0.6f, ColorOf(0x2B3440FF, kLamplit),
            wood);
  }
  AddSolid(
      faces,
      Around(frame, {0.0f, height - 0.1f, 0.0f}, head * 1.08f, sides, turn),
      Around(frame, {0.0f, height + 0.15f, 0.0f}, head * 1.08f, sides, turn),
      wood, wood);
  AddSolid(
      faces,
      Around(frame, {0.0f, height + 0.15f, 0.0f}, head * 1.12f, sides, turn),
      Around(frame, {0.0f, height + 0.95f, 0.0f}, head * 0.8f, sides, turn),
      cap, cap);
  AddCone(faces, frame, {0.0f, height + 0.95f, 0.0f}, head * 0.8f, 0.7f, sides,
          turn, Shade(cap, 0.9f), cap);
  AddKnob(faces, frame.At(0.0f, height + 1.7f, 0.0f), 0.1f, wood);
  // The shaft out of the cap's front to the sails' hub.
  const float hub_y = height + 0.55f;
  const float hub_z = head * 1.12f + 0.45f;
  AddBar(faces, frame.At(0.0f, hub_y, 0.0f), frame.At(0.0f, hub_y, hub_z),
         0.12f, wood);
  AddBox(faces, frame, {-0.2f, hub_y - 0.2f, hub_z - 0.05f},
         {0.2f, hub_y + 0.2f, hub_z + 0.2f}, Shade(wood, 0.8f));
  movers.push_back({.kind = Mover::Kind::kSails,
                    .at = frame.At(0.0f, hub_y, hub_z + 0.25f),
                    .ahead = frame.ahead,
                    .right = frame.right,
                    .sails = static_cast<int>(windmill.sails()),
                    .length = windmill.sail_length(),
                    .width = windmill.sail_width(),
                    .turns = windmill.turns(),
                    .cloth = ColorOf(windmill.cloth()),
                    .frame = wood,
                    .phase = 0.7f * static_cast<float>(placed.index)});
}

void AddStall(std::vector<Face>& faces, const Placed& placed) {
  const world::Stall& stall = placed.building.stall();
  const Frame& frame = placed.frame;
  const uint32_t seed = 1000u + static_cast<uint32_t>(placed.index);
  const float w = stall.width() / 2.0f;
  const float d = stall.depth() / 2.0f;
  const float height = stall.height();
  const Color wood = ColorOf(stall.wood(), kWood);
  // Four posts, the back two taller, as the awning slopes to the front.
  const float back = height + 0.45f;
  for (const float x : {-w + 0.08f, w - 0.08f}) {
    AddBox(faces, frame, {x - 0.07f, placed.foot - 0.1f, d - 0.17f},
           {x + 0.07f, height, d - 0.03f}, wood);
    AddBox(faces, frame, {x - 0.07f, placed.foot - 0.1f, -d + 0.03f},
           {x + 0.07f, back, -d + 0.17f}, wood);
  }
  // The counter of three planks on its front, and its top, and a shelf
  // behind.
  constexpr float kCounter = 0.95f;
  for (int plank = 0; plank < 3; ++plank) {
    const float low = placed.foot + (kCounter - placed.foot) *
                                        static_cast<float>(plank) / 3.0f;
    const float high = placed.foot + (kCounter - placed.foot) *
                                         static_cast<float>(plank + 1) / 3.0f;
    AddBox(faces, frame, {-w + 0.02f, low, d - 0.6f},
           {w - 0.02f, high - 0.01f, d - 0.05f},
           Shade(wood, 0.88f + 0.12f * Roll(seed, plank, 0)));
  }
  AddBox(faces, frame, {-w - 0.03f, kCounter, d - 0.66f},
         {w + 0.03f, kCounter + 0.07f, d}, Shade(wood, 1.12f));
  AddBox(faces, frame, {-w + 0.1f, 1.1f, -d + 0.05f},
         {w - 0.1f, 1.16f, -d + 0.45f}, wood);
  // The awning in stripes of its two colours, from the back over the front,
  // where a valance of points hangs from each stripe.
  const int stripes = static_cast<int>(stall.stripes());
  const std::array<Color, 2> colors = {ColorOf(stall.awning()),
                                       ColorOf(stall.stripe())};
  const float from = -w - 0.15f;
  const float across = 2.0f * w + 0.3f;
  const float z_back = -d - 0.12f;
  const float z_front = d + 0.5f;
  // Along the line from the back posts' tops to the front posts'.
  const float slope = (back - height) / (2.0f * d - 0.2f);
  const float y_back = back + (-d + 0.1f - z_back) * slope;
  const float y_front = height - (z_front - d + 0.1f) * slope;
  for (int k = 0; k < stripes; ++k) {
    const float x0 = from + across * static_cast<float>(k) / stripes;
    const float x1 = from + across * static_cast<float>(k + 1) / stripes;
    const Color color = colors.at(k % 2);
    const std::vector<Vector3> low = {
        frame.At(x0, y_back, z_back), frame.At(x1, y_back, z_back),
        frame.At(x1, y_front, z_front), frame.At(x0, y_front, z_front)};
    std::vector<Vector3> high = low;
    for (Vector3& corner : high) {
      corner.y += 0.05f;
    }
    AddSolid(faces, low, high, Shade(color, 0.85f), color);
    AddSheet(faces,
             {frame.At(x0, y_front + 0.02f, z_front),
              frame.At(x1, y_front + 0.02f, z_front),
              frame.At(x1, y_front - 0.22f, z_front),
              frame.At((x0 + x1) / 2.0f, y_front - 0.34f, z_front),
              frame.At(x0, y_front - 0.22f, z_front)},
             Vector3Scale(frame.ahead, 0.03f), color);
  }
  // A crate of goods for each colour, heaped up, along the counter.
  const int goods = stall.goods_size();
  if (goods > 0) {
    const float each = (2.0f * w - 0.2f) / static_cast<float>(goods);
    const float crate = std::min(0.6f, each - 0.08f);
    for (int k = 0; k < goods; ++k) {
      const float x = -w + 0.1f + each * (static_cast<float>(k) + 0.5f);
      const float z = d - 0.33f;
      const float y = kCounter + 0.07f;
      AddBox(faces, frame, {x - crate / 2.0f, y, z - 0.2f},
             {x + crate / 2.0f, y + 0.2f, z + 0.2f}, Shade(wood, 0.95f),
             Shade(wood, 0.7f));
      const Color fruit = ColorOf(stall.goods(k));
      AddSolid(faces,
               {frame.At(x - crate / 2.0f + 0.03f, y + 0.19f, z - 0.17f),
                frame.At(x + crate / 2.0f - 0.03f, y + 0.19f, z - 0.17f),
                frame.At(x + crate / 2.0f - 0.03f, y + 0.19f, z + 0.17f),
                frame.At(x - crate / 2.0f + 0.03f, y + 0.19f, z + 0.17f)},
               {frame.At(x - crate / 4.0f, y + 0.27f, z - 0.08f),
                frame.At(x + crate / 4.0f, y + 0.27f, z - 0.08f),
                frame.At(x + crate / 4.0f, y + 0.27f, z + 0.08f),
                frame.At(x - crate / 4.0f, y + 0.27f, z + 0.08f)},
               Shade(fruit, 0.85f), fruit, false);
      for (int piece = 0; piece < 5; ++piece) {
        const float px =
            x + (Roll(seed, k * 8 + piece, 1) - 0.5f) * crate * 0.7f;
        const float pz = z + (Roll(seed, k * 8 + piece, 2) - 0.5f) * 0.28f;
        AddKnob(
            faces,
            frame.At(px, y + 0.27f + 0.03f * Roll(seed, k * 8 + piece, 3), pz),
            0.065f, Shade(fruit, 0.9f + 0.2f * Roll(seed, k * 8 + piece, 4)));
      }
    }
  }
  // A barrel under the awning, at the back.
  const Frame barrel = FrameAt(frame.At(w - 0.45f, 0.0f, -d + 0.45f), 0.0f);
  const Color staves = Shade(wood, 0.9f);
  for (int k = 0; k < 3; ++k) {
    const float low =
        placed.foot + (0.8f - placed.foot) * static_cast<float>(k) / 3.0f;
    const float high =
        placed.foot + (0.8f - placed.foot) * static_cast<float>(k + 1) / 3.0f;
    const float bulge = k == 1 ? 0.33f : 0.3f;
    AddSolid(
        faces,
        Around(barrel, {0.0f, low, 0.0f}, k == 0 ? 0.28f : bulge, 10, 0.0f),
        Around(barrel, {0.0f, high, 0.0f}, k == 2 ? 0.28f : bulge, 10, 0.0f),
        staves, Shade(staves, 0.8f));
  }
}

// The alphas that mark a bulb, which the world's shader lights in its own
// colour and twinkles, a star, which it lights steadily, and needles and
// bark, which it gives a rim of light, as it does a tree's.
constexpr unsigned char kBulb = 250;
constexpr unsigned char kStarlit = 249;
constexpr unsigned char kNeedles = 252;
constexpr unsigned char kBark = 253;

// A bulb, as eight faces of one colour, whose last bits differ from the next
// bulb's, which sets it twinkling out of step with it.
void AddBulb(std::vector<Face>& faces, Vector3 at, float radius, Color color,
             int index) {
  const auto nudge = [](unsigned char channel, int by) {
    return static_cast<unsigned char>(std::clamp(channel + by, 0, 255));
  };
  const Color own = {nudge(color.r, index % 5 - 2),
                     nudge(color.g, (index / 5) % 5 - 2),
                     nudge(color.b, (index / 25) % 5 - 2), kBulb};
  const std::array<Vector3, 6> tips = {
      Vector3{at.x + radius, at.y, at.z},
      Vector3{at.x - radius, at.y, at.z},
      Vector3{at.x, at.y + radius * 1.3f, at.z},
      Vector3{at.x, at.y - radius * 1.3f, at.z},
      Vector3{at.x, at.y, at.z + radius},
      Vector3{at.x, at.y, at.z - radius}};
  for (const int x : {0, 1}) {
    for (const int y : {2, 3}) {
      for (const int z : {4, 5}) {
        AddFacing(faces, tips[x], tips[y], tips[z], at, own);
      }
    }
  }
}

// A star of five points, `radius` to its points, in the plane of `across`
// and up, with a ridge from its middle out to each point on both sides.
void AddStar(std::vector<Face>& faces, Vector3 middle, Vector3 across,
             Vector3 out, float radius, Color color) {
  std::array<Vector3, 10> outline{};
  for (std::size_t k = 0; k < outline.size(); ++k) {
    const float angle = kPi / 2.0f + kPi * static_cast<float>(k) / 5.0f;
    const float reach = k % 2 == 0 ? radius : radius * 0.42f;
    outline[k] = Vector3Add(
        middle, Vector3Add(Vector3Scale(across, std::cos(angle) * reach),
                           Vector3{0.0f, std::sin(angle) * reach, 0.0f}));
  }
  for (const float side : {1.0f, -1.0f}) {
    const Vector3 peak =
        Vector3Add(middle, Vector3Scale(out, side * radius * 0.28f));
    for (std::size_t k = 0; k < outline.size(); ++k) {
      AddFacing(faces, outline[k], outline[(k + 1) % outline.size()], peak,
                middle, color);
    }
  }
}

// How high the tips of a Christmas tree's lowest boughs are, and how tall
// each tier is, which the tiers overlap by.
constexpr float kLowestBoughs = 0.7f;

float TierHeight(const world::ChristmasTree& tree) {
  return (tree.height() - kLowestBoughs) /
         (0.9f * static_cast<float>(tree.tiers()) + 0.8f);
}

void AddChristmasTree(std::vector<Face>& faces, const Placed& placed) {
  const world::ChristmasTree& tree = placed.building.christmas_tree();
  const Frame& frame = placed.frame;
  const uint32_t seed = 900u + static_cast<uint32_t>(placed.index);
  const int tiers = static_cast<int>(tree.tiers());
  const int boughs = static_cast<int>(tree.boughs());
  const float tier = TierHeight(tree);
  const Color needles = ColorOf(tree.needles(), kNeedles);
  const Color star = ColorOf(tree.star(), kStarlit);
  AddSolid(faces,
           Around(frame, {0.0f, placed.foot - 0.2f, 0.0f}, 0.24f, 7, 0.0f),
           Around(frame, {0.0f, kLowestBoughs + tier, 0.0f}, 0.16f, 7, 0.0f),
           ColorOf(tree.trunk(), kBark), ColorOf(tree.trunk(), kBark));
  int bulb = 0;
  int bauble = 0;
  for (int i = 0; i < tiers; ++i) {
    // Each tier narrower than the one under it, a little higher than the
    // last overlaps it, and turned half a bough from it.
    const float share = static_cast<float>(i) / static_cast<float>(tiers);
    const float reach = tree.radius() * (1.0f - 0.8f * share);
    const float rim = kLowestBoughs + 0.9f * tier * static_cast<float>(i);
    const float apex = i + 1 == tiers ? tree.height() : rim + 1.7f * tier;
    const float turn = kPi / static_cast<float>(boughs) *
                       (static_cast<float>(i % 2) + 0.3f * Roll(seed, i, 0));
    // The boughs' tips droop, and between them the edge comes in and up.
    std::vector<Vector3> edge;
    for (int k = 0; k < 2 * boughs; ++k) {
      const float angle =
          turn + kPi * static_cast<float>(k) / static_cast<float>(boughs);
      const bool tip = k % 2 == 0;
      const float out =
          reach * (tip ? 1.0f - 0.08f * Roll(seed, i * 40 + k, 1) : 0.68f);
      const float y = tip ? rim - 0.15f * tier : rim + 0.22f * tier;
      edge.push_back(frame.At(out * std::cos(angle), y, out * std::sin(angle)));
    }
    const Vector3 top = frame.At(0.0f, apex, 0.0f);
    const Vector3 inside = frame.At(0.0f, rim, 0.0f);
    const Vector3 under = frame.At(0.0f, rim + 0.38f * tier, 0.0f);
    const float tint = 0.96f + 0.08f * Roll(seed, i, 2);
    for (std::size_t k = 0; k < edge.size(); ++k) {
      const Vector3& from = edge[k];
      const Vector3& to = edge[(k + 1) % edge.size()];
      AddFacing(faces, from, to, top, inside,
                Shade(needles, tint * (k % 2 == 0 ? 1.06f : 0.92f)));
      AddFacing(faces, from, to, under, top, Shade(needles, 0.62f));
    }
    for (int k = 0; k < boughs; ++k) {
      const Vector3 tip = edge[2 * k];
      const Vector3 out = Vector3Normalize(
          Vector3Subtract(tip, Vector3Lerp(inside, top, 0.3f)));
      // The bulbs along the ridge from the top to the tip, in turn.
      for (int b = 0; b < static_cast<int>(tree.bulbs()); ++b) {
        const float along =
            tree.bulbs() > 1 ? 0.9f - 0.4f * static_cast<float>(b) /
                                          static_cast<float>(tree.bulbs() - 1)
                             : 0.9f;
        const Vector3 at =
            Vector3Add(Vector3Lerp(top, tip, along), Vector3Scale(out, 0.04f));
        AddBulb(faces, at, 0.075f,
                ColorOf(tree.lights(bulb % tree.lights_size())), bulb);
        ++bulb;
      }
      // A bauble under alternate tips.
      if (tree.baubles_size() > 0 && (k + i) % 2 == 0) {
        const Vector3 hung =
            Vector3Add(Vector3Lerp(tip, inside, 0.12f), {0.0f, -0.2f, 0.0f});
        AddKnob(faces, hung, 0.12f,
                ColorOf(tree.baubles(bauble % tree.baubles_size())));
        ++bauble;
      }
    }
  }
  // The star on top, two crossed, which shows it from all sides.
  const Vector3 middle = frame.At(0.0f, tree.height() + 0.32f, 0.0f);
  AddStar(faces, middle, frame.right, frame.ahead, 0.5f, star);
  AddStar(faces, middle, frame.ahead, frame.right, 0.5f, star);
  // The presents round its foot, under the lowest boughs, each tied with a
  // ribbon of the star's colour and a bow.
  const Color ribbon = ColorOf(tree.star());
  for (int p = 0; p < static_cast<int>(tree.presents()); ++p) {
    const float angle = 2.0f * kPi *
                        (static_cast<float>(p) + 0.4f * Roll(seed, p, 3)) /
                        static_cast<float>(tree.presents());
    const float out = tree.radius() * (0.42f + 0.2f * Roll(seed, p, 4));
    const Frame box =
        FrameAt(frame.At(out * std::cos(angle), -0.1f, out * std::sin(angle)),
                YawOf(placed) + 2.0f * kPi * Roll(seed, p, 5));
    const float w = 0.3f + 0.16f * Roll(seed, p, 6);
    const float d = 0.28f + 0.16f * Roll(seed, p, 7);
    const float h = 0.3f + 0.18f * Roll(seed, p, 8);
    AddBox(faces, box, {-w / 2.0f, 0.0f, -d / 2.0f}, {w / 2.0f, h, d / 2.0f},
           ColorOf(tree.paper(p % tree.paper_size())));
    AddBox(faces, box, {-0.035f, 0.0f, -d / 2.0f - 0.006f},
           {0.035f, h + 0.008f, d / 2.0f + 0.006f}, ribbon);
    AddBox(faces, box, {-w / 2.0f - 0.006f, 0.0f, -0.035f},
           {w / 2.0f + 0.006f, h + 0.008f, 0.035f}, ribbon);
    AddKnob(faces, box.At(0.0f, h + 0.05f, 0.0f), 0.07f, ribbon);
  }
}

void AddFlag(std::vector<Face>& faces, std::vector<Mover>& movers,
             const Placed& placed) {
  const world::Flag& flag = placed.building.flag();
  const Frame& frame = placed.frame;
  const float height = flag.height();
  const Color pole = ColorOf(flag.pole(), kWood);
  AddSolid(faces,
           Around(frame, {0.0f, placed.foot - 0.2f, 0.0f}, 0.38f, 8, 0.0f),
           Around(frame, {0.0f, 0.3f, 0.0f}, 0.3f, 8, 0.0f), kFootings,
           Shade(kFootings, 0.9f));
  AddBar(faces, frame.At(0.0f, 0.0f, 0.0f), frame.At(0.0f, height, 0.0f), 0.06f,
         pole);
  const Color band = flag.band() != 0 ? ColorOf(flag.band()) : BLANK;
  AddKnob(faces, frame.At(0.0f, height + 0.08f, 0.0f), 0.1f,
          band.a > 0 ? band : Color{214, 176, 74, 255});
  movers.push_back({.kind = Mover::Kind::kCloth,
                    .at = frame.At(0.0f, height - 0.08f, 0.0f),
                    .fly = flag.fly(),
                    .drop = flag.drop(),
                    .tails = static_cast<int>(flag.tails()),
                    .cloth = ColorOf(flag.cloth()),
                    .band = band,
                    .phase = 2.3f * static_cast<float>(placed.index)});
}

// How wide the passage under a gatehouse is.
float SpanOf(const Placed& placed, const world::Town& town) {
  const world::Gatehouse& gatehouse = placed.building.gatehouse();
  return gatehouse.way() != world::Gatehouse::NONE ? town.way_in()
                                                   : gatehouse.span();
}

// The faces of the building, and its moving parts.
void Build(const Placed& placed, float span, std::vector<Face>& faces,
           std::vector<Mover>& movers) {
  switch (placed.building.kind_case()) {
    case world::Building::kHouse:
      AddHouse(faces, movers, placed);
      break;
    case world::Building::kTower:
      AddTower(faces, movers, placed);
      break;
    case world::Building::kWell:
      AddWell(faces, placed);
      break;
    case world::Building::kGatehouse:
      AddGatehouse(faces, movers, placed, span);
      break;
    case world::Building::kWindmill:
      AddWindmill(faces, movers, placed);
      break;
    case world::Building::kStall:
      AddStall(faces, placed);
      break;
    case world::Building::kFlag:
      AddFlag(faces, movers, placed);
      break;
    case world::Building::kChristmasTree:
      AddChristmasTree(faces, placed);
      break;
    case world::Building::KIND_NOT_SET:
      break;
  }
}

// Adds the cloth of a flag or a pennant, in the wind blowing `way` at
// `strength` metres a second, at the clock.
void AddCloth(std::vector<Face>& faces, const Mover& mover, Vector2 way,
              float strength, float clock) {
  constexpr int kAlong = 9;
  const int rows = 4 * std::max(mover.tails, 1);
  // From hanging down the pole in a calm to flying straight out in a gale.
  const float blown = std::clamp(strength / 6.0f, 0.0f, 1.0f);
  const float sag = 0.12f + 1.15f * (1.0f - blown);
  const Vector3 out = {way.x * std::cos(sag), -std::sin(sag),
                       way.y * std::cos(sag)};
  const Vector3 side = {-way.y, 0.0f, way.x};
  const float speed = 3.0f + 5.0f * blown;
  const float ripple = 0.05f + 0.1f * blown;
  std::vector<Vector3> grid((kAlong + 1) * (rows + 1));
  for (int i = 0; i <= kAlong; ++i) {
    const float share = static_cast<float>(i) / kAlong;
    const float drop = mover.drop * (1.0f - mover.narrows * share);
    const float top = (mover.drop - drop) / 2.0f;
    for (int j = 0; j <= rows; ++j) {
      float along = mover.fly * share;
      // The free end cut into tails, a notch between each two.
      if (i == kAlong && mover.tails > 1) {
        for (int notch = 1; notch < mover.tails; ++notch) {
          const float from = std::abs(static_cast<float>(j - 4 * notch));
          along -= 0.3f * mover.fly * std::max(0.0f, 1.0f - from / 2.0f);
        }
      }
      const float wave =
          ripple * mover.fly * share *
          std::sin(6.5f * share - clock * speed + mover.phase +
                   0.4f * static_cast<float>(j) / static_cast<float>(rows));
      const float down =
          top + drop * static_cast<float>(j) / static_cast<float>(rows);
      grid[i * (rows + 1) + j] =
          Vector3Add(Vector3Add(mover.at, Vector3Scale(out, along)),
                     Vector3Add(Vector3Scale(side, wave), {0.0f, -down, 0.0f}));
    }
  }
  for (int i = 0; i < kAlong; ++i) {
    for (int j = 0; j < rows; ++j) {
      const bool edge = j == 0 || j == rows - 1;
      const Color color = edge && mover.band.a > 0 ? mover.band : mover.cloth;
      const Vector3& a = grid[i * (rows + 1) + j];
      const Vector3& b = grid[(i + 1) * (rows + 1) + j];
      const Vector3& c = grid[(i + 1) * (rows + 1) + j + 1];
      const Vector3& e = grid[i * (rows + 1) + j + 1];
      // Both of its sides.
      faces.push_back({a, b, c, color});
      faces.push_back({a, c, e, color});
      faces.push_back({a, c, b, color});
      faces.push_back({a, e, c, color});
    }
  }
}

// Adds the puffs of smoke from a chimney, each rising from it, swelling and
// drifting downwind as it goes, then shrinking away as it thins out, tumbling
// slowly.
void AddSmoke(std::vector<Face>& faces, const Mover& mover, Vector2 way,
              float strength, float clock) {
  constexpr int kPuffs = 7;
  const float drift = 0.25f + 0.35f * std::min(strength, 6.0f);
  for (int k = 0; k < kPuffs; ++k) {
    const auto puff = static_cast<float>(k);
    const float age =
        std::fmod(clock * 0.22f + mover.phase + puff / kPuffs, 1.0f);
    const float rise = 3.4f * age;
    // Each puff wanders off the line downwind as it grows, by its own way.
    const float wander = 0.1f + 0.6f * age;
    const Vector3 at = {mover.at.x + way.x * drift * rise +
                            wander * std::sin(0.7f * clock + 2.3f * puff),
                        mover.at.y + rise,
                        mover.at.z + way.y * drift * rise +
                            wander * std::cos(0.5f * clock + 1.7f * puff)};
    const float size =
        std::max(0.02f, (0.2f + 0.65f * age) * (1.0f - std::pow(age, 6.0f)));
    const float turn = 1.7f * puff + 0.6f * clock;
    const Vector3 across = {std::cos(turn) * size, 0.0f, std::sin(turn) * size};
    const Vector3 along = {-std::sin(turn) * size, 0.0f, std::cos(turn) * size};
    const std::array<Vector3, 6> tips = {
        Vector3Add(at, across),
        Vector3Subtract(at, across),
        Vector3{at.x, at.y + 0.8f * size, at.z},
        Vector3{at.x, at.y - 0.7f * size, at.z},
        Vector3Add(at, along),
        Vector3Subtract(at, along)};
    // Lit a little from within, so that its underside stays pale.
    const Color color = Shade(mover.cloth, 1.05f + 0.15f * age);
    for (const int x : {0, 1}) {
      for (const int y : {2, 3}) {
        for (const int z : {4, 5}) {
          AddFacing(faces, tips.at(x), tips.at(y), tips.at(z), at,
                    Shade(color, y == 2 ? 1.05f : 0.95f));
        }
      }
    }
  }
}

// Adds a windmill's sails, turned by `turned` radians.
void AddSails(std::vector<Face>& faces, const Mover& mover, float turned) {
  const Vector3 up = {0.0f, 1.0f, 0.0f};
  for (int k = 0; k < mover.sails; ++k) {
    const float angle = turned + 2.0f * kPi * static_cast<float>(k) /
                                     static_cast<float>(mover.sails);
    const Vector3 out = Vector3Add(Vector3Scale(mover.right, std::cos(angle)),
                                   Vector3Scale(up, std::sin(angle)));
    const Vector3 across =
        Vector3Add(Vector3Scale(mover.right, -std::sin(angle)),
                   Vector3Scale(up, std::cos(angle)));
    const auto at = [&](float along, float aside, float ahead) {
      return Vector3Add(mover.at,
                        Vector3Add(Vector3Add(Vector3Scale(out, along),
                                              Vector3Scale(across, aside)),
                                   Vector3Scale(mover.ahead, ahead)));
    };
    const float length = mover.length;
    const float width = mover.width;
    const float start = 0.22f * length;
    AddBar(faces, at(-0.25f, 0.0f, 0.0f), at(length, 0.0f, 0.0f), 0.08f,
           mover.frame);
    AddBar(faces, at(start, width, 0.0f), at(length, width, 0.0f), 0.035f,
           mover.frame);
    constexpr int kRungs = 5;
    for (int rung = 0; rung <= kRungs; ++rung) {
      const float along =
          start + (length - start) * static_cast<float>(rung) / kRungs;
      AddBar(faces, at(along, 0.0f, 0.0f), at(along, width, 0.0f), 0.03f,
             mover.frame);
    }
    const std::vector<Vector3> cloth = {
        at(start + 0.05f, 0.1f, -0.06f), at(length - 0.05f, 0.1f, -0.06f),
        at(length - 0.05f, width - 0.03f, -0.06f),
        at(start + 0.05f, width - 0.03f, -0.06f)};
    AddSheet(faces, cloth, Vector3Scale(mover.ahead, -0.02f), mover.cloth);
  }
}

}  // namespace

std::vector<Placed> PlaceBuildings(const Terrain& terrain,
                                   const world::Town& town) {
  std::vector<Placed> placed;
  if (terrain.town() <= 0.0f) {
    return placed;
  }
  for (int k = 0; k < town.buildings_size(); ++k) {
    Placed building{.building = Filled(town.buildings(k)), .index = k};
    const world::Building& filled = building.building;
    float yaw = filled.facing() * kDegree;
    Vector3 at = {filled.x(), 0.0f, filled.z()};
    bool on_the_street = false;
    if (filled.has_gatehouse() &&
        filled.gatehouse().way() != world::Gatehouse::NONE) {
      const int way = static_cast<int>(filled.gatehouse().way()) - 1;
      const Place wall = terrain.WayIn(way);
      at = {wall.x, 0.0f, wall.z};
      yaw = kPi / 2.0f * static_cast<float>(way);
      on_the_street = true;
    }
    building.frame = FrameAt(at, yaw);
    switch (filled.kind_case()) {
      case world::Building::kHouse:
        building.half_x = filled.house().width() / 2.0f;
        building.half_z = filled.house().depth() / 2.0f;
        break;
      case world::Building::kTower:
        building.half_x = building.half_z = filled.tower().radius();
        break;
      case world::Building::kWell:
        building.half_x = building.half_z = filled.well().radius();
        break;
      case world::Building::kWindmill:
        building.half_x = building.half_z = filled.windmill().radius();
        break;
      case world::Building::kStall:
        building.half_x = filled.stall().width() / 2.0f;
        building.half_z = filled.stall().depth() / 2.0f;
        break;
      case world::Building::kGatehouse:
        building.half_x =
            SpanOf(building, town) / 2.0f + filled.gatehouse().tower();
        building.half_z = filled.gatehouse().depth() / 2.0f;
        on_the_street = true;
        break;
      case world::Building::kFlag:
        building.half_x = building.half_z = 0.3f;
        break;
      case world::Building::kChristmasTree:
        building.half_x = building.half_z =
            0.75f * filled.christmas_tree().radius();
        break;
      case world::Building::KIND_NOT_SET:
        continue;
    }
    Settle(building, terrain, on_the_street);
    placed.push_back(std::move(building));
  }
  return placed;
}

std::vector<Piece> BuildingPieces(const std::vector<Placed>& placed,
                                  const world::Town& town) {
  std::vector<Piece> pieces;
  std::vector<Mover> movers;
  for (const Placed& building : placed) {
    Piece piece{.at = building.frame.origin};
    const float span =
        building.building.has_gatehouse() ? SpanOf(building, town) : 0.0f;
    Build(building, span, piece.faces, movers);
    pieces.push_back(std::move(piece));
  }
  return pieces;
}

std::vector<Mover> BuildingMovers(const std::vector<Placed>& placed,
                                  const world::Town& town) {
  std::vector<Mover> movers;
  std::vector<Face> faces;
  for (const Placed& building : placed) {
    if (!building.building.has_well() && !building.building.has_stall() &&
        !building.building.has_christmas_tree()) {
      const float span =
          building.building.has_gatehouse() ? SpanOf(building, town) : 0.0f;
      Build(building, span, faces, movers);
    }
  }
  return movers;
}

std::vector<Vector3> TreeLights(const std::vector<Placed>& placed) {
  std::vector<Vector3> lights;
  for (const Placed& building : placed) {
    if (building.building.has_christmas_tree()) {
      lights.push_back(building.frame.At(
          0.0f, 0.45f * building.building.christmas_tree().height(), 0.0f));
    }
  }
  return lights;
}

Movers::Movers(std::vector<Mover> movers, Shader shader)
    : movers_(std::move(movers)), turned_(movers_.size(), 0.0f) {
  for (std::size_t k = 0; k < movers_.size(); ++k) {
    turned_[k] = movers_[k].phase;
  }
  // As many triangles as they ever have, which moving doesn't change.
  Update(0.0f, {});
  most_ = shown_;
  if (most_ == 0) {
    return;
  }
  Mesh mesh{};
  mesh.vertexCount = most_;
  mesh.triangleCount = most_ / 3;
  mesh.vertices = static_cast<float*>(MemAlloc(most_ * 3 * sizeof(float)));
  mesh.normals = static_cast<float*>(MemAlloc(most_ * 3 * sizeof(float)));
  mesh.colors = static_cast<unsigned char*>(MemAlloc(most_ * 4));
  UploadMesh(&mesh, true);
  model_ = LoadModelFromMesh(mesh);
  model_.materials[0].shader = shader;
  Update(0.0f, {});
}

Movers::~Movers() {
  if (most_ > 0) {
    UnloadModel(model_);
  }
}

void Movers::Add(const std::vector<Face>& faces) {
  for (const Face& face : faces) {
    const Vector3 normal = FaceNormal(face.a, face.b, face.c);
    for (const Vector3& corner : {face.a, face.b, face.c}) {
      positions_.insert(positions_.end(), {corner.x, corner.y, corner.z});
      normals_.insert(normals_.end(), {normal.x, normal.y, normal.z});
      colors_.insert(colors_.end(),
                     {face.color.r, face.color.g, face.color.b, face.color.a});
    }
  }
}

void Movers::Update(float seconds, Vector2 wind) {
  clock_ += seconds;
  // The cloth turns to the wind, and the wind's strength eases, over a few
  // seconds, so that a gust doesn't snap it round.
  const float strength = Vector2Length(wind);
  const float ease = std::min(1.0f, seconds * 0.8f);
  if (strength_ == 0.0f && strength > 0.05f) {
    // The first wind they feel, as the town is drawn, they take at once.
    way_ = Vector2Scale(wind, 1.0f / strength);
    strength_ = strength;
  }
  if (strength > 0.05f) {
    way_ = Vector2Normalize(
        Vector2Lerp(way_, Vector2Scale(wind, 1.0f / strength), ease));
  }
  strength_ += (strength - strength_) * ease;
  positions_.clear();
  normals_.clear();
  colors_.clear();
  std::vector<Face> faces;
  for (std::size_t k = 0; k < movers_.size(); ++k) {
    const Mover& mover = movers_[k];
    if (mover.kind == Mover::Kind::kSails) {
      const float speed = 2.0f * kPi * mover.turns / 60.0f *
                          (0.6f + 0.25f * std::min(strength_, 4.0f));
      turned_[k] = std::remainder(turned_[k] + speed * seconds, 2.0f * kPi);
      AddSails(faces, mover, turned_[k]);
    } else if (mover.kind == Mover::Kind::kSmoke) {
      AddSmoke(faces, mover, way_, strength_, clock_);
    } else {
      AddCloth(faces, mover, way_, strength_, clock_);
    }
  }
  Add(faces);
  shown_ = static_cast<int>(positions_.size() / 3);
  if (most_ == 0 || shown_ == 0) {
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

void Movers::Draw() const {
  if (most_ == 0 || shown_ == 0) {
    return;
  }
  DrawMesh(model_.meshes[0], model_.materials[0], MatrixIdentity());
}

}  // namespace nanommo
