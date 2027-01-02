#include "client/scenery/buildings.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/figures/emblems.h"
#include "client/render/parting.h"
#include "client/scenery/firs.h"
#include "client/scenery/fountain.h"
#include "client/scenery/houses.h"
#include "client/scenery/palisade.h"
#include "client/scenery/paving.h"
#include "client/scenery/street.h"
#include "client/scenery/trees.h"
#include "common/content/buildings.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kDegree = kPi / 180.0f;

constexpr Color kFootings = {138, 130, 118, 255};
constexpr Color kRope = {150, 128, 92, 255};
constexpr Color kIron = {58, 54, 52, 255};
constexpr Color kBrass = {214, 176, 74, 255};

float YawOf(const Placed& placed) {
  return std::atan2(placed.frame.right.z, placed.frame.right.x);
}

void AddSheet(std::vector<Face>& faces, const std::vector<Vector3>& corners,
              Vector3 across, Color color) {
  std::vector<Vector3> back;
  back.reserve(corners.size());
  for (const Vector3& corner : corners) {
    back.push_back(Vector3Add(corner, across));
  }
  AddSolid(faces, corners, back, color, color);
}

void AddSlit(std::vector<Face>& faces, const Frame& frame, float angle,
             float out, float y, float tall, Color glass, Color surround) {
  const Frame facing =
      FrameAt(frame.At(out * std::cos(angle), 0.0f, out * std::sin(angle)),
              std::atan2(frame.right.z, frame.right.x) - angle + kPi / 2.0f);
  AddBox(faces, facing, {-0.2f, y - 0.12f, -0.12f},
         {0.2f, y + tall + 0.12f, 0.02f}, surround);
  AddBox(faces, facing, {-0.08f, y, -0.1f}, {0.08f, y + tall, 0.04f}, glass);
}

// The floor is at the highest ground under it, and its foot at the lowest.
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
  const float turn = kPi / 2.0f - kPi / static_cast<float>(sides);
  const auto radius = [&](float y) {
    return foot + (head - foot) * std::clamp(y / height, 0.0f, 1.0f);
  };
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
  AddKnob(faces, frame.At(0.0f, pole + 0.06f, 0.0f), 0.08f, kBrass);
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

void AddWell(BuiltParts& parts, const Placed& placed, float snow) {
  std::vector<Face>& faces = parts.solid;
  const world::Well& well = placed.building.well();
  const Frame& frame = placed.frame;
  const uint32_t seed = 700u + static_cast<uint32_t>(placed.index);
  const float outer = well.radius();
  const float inner = std::max(outer - 0.26f, outer * 0.6f);
  const float tall = well.height();
  const Color stone = ColorOf(well.stone());
  const Color wood = ColorOf(well.wood(), kWood);
  constexpr int kStones = 12;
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
  AddSolid(faces,
           Around(frame, {0.0f, tall - 0.6f, 0.0f}, inner, kStones, 0.0f),
           Around(frame, {0.0f, tall - 0.5f, 0.0f}, inner, kStones, 0.0f),
           ColorOf(well.water()), ColorOf(well.water()));
  if (well.roof() <= 0.0f) {
    return;
  }
  const float ridge = tall + well.roof();
  const float post = outer - 0.12f;
  for (const float side : {-1.0f, 1.0f}) {
    AddBox(faces, frame, {side * post - 0.08f, tall - 0.1f, -0.08f},
           {side * post + 0.08f, ridge - 0.08f, 0.08f}, wood);
  }
  // Less lies on so small a roof.
  Carpenter carpenter(frame, seed, 0.0f, 0.62f * snow, parts);
  const float under = tall + 0.66f * well.roof();
  AddRoof(carpenter,
          {.along = outer,
           .across = 0.75f * outer,
           .top = under,
           .slope = 0.36f * well.roof() / (0.75f * outer),
           .overhang = 0.35f,
           .sweep = 0.4f,
           .sag = 0.07f},
          ColorOf(well.roof_color()), wood);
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
      AddKnob(faces, frame.At(middle, tip + 1.06f, 0.0f), 0.08f, kBrass);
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
  for (const float face : {-1.0f, 1.0f}) {
    AddBox(faces, frame, {-half - tower - 0.05f, walk - 0.2f, face * d - 0.08f},
           {half + tower + 0.05f, walk, face * d + 0.08f}, Shade(stone, 1.08f));
    AddBox(faces, frame, {-half, walk, face * d - 0.15f},
           {half, walk + 0.35f, face * d + 0.15f}, Shade(stone, 0.95f));
    AddMerlons(faces, frame, -half, half, face * (d - 0.15f), walk + 0.34f,
               stone, seed, face > 0.0f ? 300 : 320);
  }
  if (walk - arch > 1.3f) {
    const float y = (arch + walk) / 2.0f - 0.35f;
    for (const float face : {-1.0f, 1.0f}) {
      AddBox(faces, frame, {-0.3f, y, face * d - 0.1f},
             {0.3f, y + 0.7f, face * d + 0.1f}, ColorOf(0x221C1AFF, kLamplit));
    }
  }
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
  const float back = height + 0.45f;
  for (const float x : {-w + 0.08f, w - 0.08f}) {
    AddBox(faces, frame, {x - 0.07f, placed.foot - 0.1f, d - 0.17f},
           {x + 0.07f, height, d - 0.03f}, wood);
    AddBox(faces, frame, {x - 0.07f, placed.foot - 0.1f, -d + 0.03f},
           {x + 0.07f, back, -d + 0.17f}, wood);
  }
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
  const int stripes = static_cast<int>(stall.stripes());
  const std::array<Color, 2> colors = {ColorOf(stall.awning()),
                                       ColorOf(stall.stripe())};
  const float from = -w - 0.15f;
  const float across = 2.0f * w + 0.3f;
  const float z_back = -d - 0.12f;
  const float z_front = d + 0.5f;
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

Dressing AddTree(BuiltParts& parts, const Placed& placed) {
  std::vector<Face>& faces = parts.solid;
  const world::Tree& tree = placed.building.tree();
  const uint32_t seed = 900u + static_cast<uint32_t>(placed.index);
  if (tree.has_fir()) {
    GrownTree fir{.leaf = SprayOf(tree.fir())};
    Dressing dressing = AddFir(fir.faces, tree.fir(), placed.frame,
                               -placed.foot, placed.half_x, seed);
    fir.clumps = std::move(dressing.tiers);
    parts.leafage = LeafageOf(fir, WHITE);
    faces.insert(faces.end(), fir.faces.begin(), fir.faces.end());
    return dressing;
  }
  const float metres = tree.broadleaf().height();
  const Vector3& at = placed.frame.origin;
  GrownTree grown = GrowTree(seed, metres, tree.broadleaf());
  Plant(grown, at, YawOf(placed), metres);
  parts.leafage = LeafageOf(grown, WHITE);
  faces.insert(faces.end(), grown.faces.begin(), grown.faces.end());
  const float reach = Terrain::TrunkReach({.scale = metres / kTreeHeight});
  return {
      .top = {at.x, HighestOver(grown.faces, at.x, at.z, at.y + metres), at.z},
      .presents = reach + 0.25f,
      .spread = 0.5f,
      .butt = grown.butt};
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
  if (flag.emblem() != factions::EMBLEM_NONE) {
    constexpr float kAhead = 0.16f;
    const float half = kFlagHalf * flag.drop() + 0.1f;
    const float bar = height - 0.12f;
    AddKnob(faces, frame.At(0.0f, height + 0.08f, 0.0f), 0.1f, kBrass);
    AddBar(faces, frame.At(0.0f, bar, 0.0f), frame.At(0.0f, bar, kAhead), 0.03f,
           pole);
    AddBar(faces, frame.At(-half, bar, kAhead), frame.At(half, bar, kAhead),
           0.035f, pole);
    for (const float side : {-half, half}) {
      AddKnob(faces, frame.At(side, bar, kAhead), 0.06f, kBrass);
    }
    movers.push_back({.kind = Mover::Kind::kHung,
                      .at = frame.At(0.0f, bar, kAhead),
                      .ahead = frame.ahead,
                      .right = frame.right,
                      .drop = flag.drop(),
                      .cloth = ColorOf(flag.cloth()),
                      .phase = 2.3f * static_cast<float>(placed.index),
                      .emblem = flag.emblem()});
    return;
  }
  const Color band = flag.band() != 0 ? ColorOf(flag.band()) : BLANK;
  AddKnob(faces, frame.At(0.0f, height + 0.08f, 0.0f), 0.1f,
          band.a > 0 ? band : kBrass);
  movers.push_back({.kind = Mover::Kind::kCloth,
                    .at = frame.At(0.0f, height - 0.08f, 0.0f),
                    .fly = flag.fly(),
                    .drop = flag.drop(),
                    .tails = static_cast<int>(flag.tails()),
                    .cloth = ColorOf(flag.cloth()),
                    .band = band,
                    .phase = 2.3f * static_cast<float>(placed.index)});
}

float SpanOf(const Placed& placed, const world::Town& town) {
  const world::Gatehouse& gatehouse = placed.building.gatehouse();
  return gatehouse.way() != world::Gatehouse::NONE ? town.way_in()
                                                   : gatehouse.span();
}

BuiltParts Build(const Placed& placed, float span, float snow,
                 Townscape& townscape) {
  BuiltParts parts;
  std::vector<Face>& faces = parts.solid;
  std::vector<Mover>& movers = townscape.movers;
  Dressing dressing;
  switch (placed.building.kind_case()) {
    case world::Building::kHouse: {
      parts = BuildHouse(placed, snow);
      const Color smoke = ColorOf(placed.building.house().smoke());
      for (const Vector3& top : parts.smoke) {
        townscape.chimneys.push_back({.at = top, .smoke = smoke});
      }
      break;
    }
    case world::Building::kClockTower: {
      std::vector<ClockFace> clocks;
      parts = BuildClockTower(placed, snow, clocks);
      for (const ClockFace& clock : clocks) {
        // Its right as someone who reads it has it.
        const Vector3 right = Vector3Normalize(
            Vector3CrossProduct({0.0f, 1.0f, 0.0f}, clock.out));
        movers.push_back(
            {.kind = Mover::Kind::kHands,
             .at = clock.at,
             .ahead = clock.out,
             .right = right,
             .length = clock.radius,
             .cloth = ColorOf(placed.building.clock_tower().hands())});
      }
      break;
    }
    case world::Building::kLamp:
      parts = BuildLamp(placed, snow);
      break;
    case world::Building::kProp:
      parts = BuildProp(placed, snow);
      break;
    case world::Building::kTower:
      AddTower(faces, movers, placed);
      break;
    case world::Building::kWell:
      AddWell(parts, placed, snow);
      break;
    case world::Building::kFountain:
      parts = BuildFountain(placed, snow);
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
    case world::Building::kTree:
      dressing = AddTree(parts, placed);
      parts.girth = dressing.butt.girth;
      for (const Vector3& lit : TreeLights({placed})) {
        parts.lights.push_back({.at = lit, .reach = 9.5f, .strength = 0.9f});
        parts.open = true;
      }
      break;
    case world::Building::kAutomaton:
    case world::Building::KIND_NOT_SET:
      break;
  }
  if (placed.building.decorations().empty()) {
    return parts;
  }
  if (!placed.building.has_tree()) {
    const Vector3& at = placed.frame.origin;
    dressing.top = parts.tip.value_or(
        Vector3{at.x, HighestOver(faces, at.x, at.z, at.y), at.z});
    dressing.presents = std::hypot(placed.half_x, placed.half_z) + 0.35f;
    dressing.spread = 0.5f;
  }
  AddDecorations(faces, placed.building.decorations(), dressing, placed.frame,
                 900u + static_cast<uint32_t>(placed.index));
  return parts;
}

// way is where the wind blows to, and strength is in m/s.
void AddCloth(std::vector<Face>& faces, const Mover& mover, Vector2 way,
              float strength, float clock) {
  constexpr int kAlong = 9;
  const int rows = 4 * std::max(mover.tails, 1);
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
      faces.push_back({a, b, c, color});
      faces.push_back({a, c, e, color});
      faces.push_back({a, c, b, color});
      faces.push_back({a, e, c, color});
    }
  }
}

// From a bar along `right`. It can't swing back, where its pole is.
void AddHung(std::vector<Face>& faces, const Mover& mover, Vector2 way,
             float strength, float clock) {
  const float blown = std::clamp(strength / 6.0f, 0.0f, 1.0f);
  const float along = way.x * mover.ahead.x + way.y * mover.ahead.z;
  const float swing =
      std::max(0.5f * blown * along, 0.0f) +
      (0.02f + 0.05f * blown) * (1.0f + std::sin(1.7f * clock + mover.phase));
  const float half = kFlagHalf * mover.drop;
  const auto at = [&](Vector2 share, float off) {
    const float wave = (0.012f + 0.03f * blown) * mover.drop * share.y *
                       std::sin(5.0f * share.y + 2.2f * share.x -
                                (2.0f + 3.0f * blown) * clock + mover.phase);
    const float fold = 0.018f * mover.drop * std::min(3.0f * share.y, 1.0f) *
                       std::sin(9.0f * share.x + mover.phase);
    const float down = mover.drop * share.y;
    const float out = down * std::sin(swing) + wave + fold + off;
    return Vector3{
        mover.at.x + half * share.x * mover.right.x + out * mover.ahead.x,
        mover.at.y - down * std::cos(swing),
        mover.at.z + half * share.x * mover.right.z + out * mover.ahead.z};
  };
  // Over the cloth, whose quads cut across its folds.
  const float proud = 0.01f + 0.008f * mover.drop;
  const Color thread = EmblemInk(mover.cloth);
  TraceFlag(mover.emblem, 14, 6,
            [&](const std::array<Vector2, 4>& quad, Thread part) {
              const Color color = part == Thread::kCloth ? mover.cloth : thread;
              const auto add = [&](float off, bool front) {
                const Vector3 a = at(quad[0], off);
                const Vector3 b = at(quad[1], off);
                const Vector3 c = at(quad[2], off);
                const Vector3 d = at(quad[3], off);
                if (front) {
                  faces.push_back({a, b, c, color});
                  faces.push_back({a, c, d, color});
                } else {
                  faces.push_back({a, c, b, color});
                  faces.push_back({a, d, c, color});
                }
              };
              const float off = part == Thread::kEmblem ? proud : 0.0f;
              add(-off, true);
              add(off, false);
            });
}

void AddHands(std::vector<Face>& faces, const Mover& mover, float day) {
  const float hours = std::fmod(24.0f * day, 12.0f);
  const float minutes = 60.0f * (hours - std::floor(hours));
  // Off the face one over the other, clockwise from its top.
  const auto hand = [&](float turn, float length, float half, float off) {
    const Vector3 out = Vector3Add(Vector3Scale(mover.right, std::sin(turn)),
                                   Vector3{0.0f, std::cos(turn), 0.0f});
    const Vector3 at = Vector3Add(mover.at, Vector3Scale(mover.ahead, off));
    AddBar(faces, Vector3Add(at, Vector3Scale(out, -0.16f * length)),
           Vector3Add(at, Vector3Scale(out, length)), half, mover.cloth);
  };
  hand(kPi * hours / 6.0f, 0.52f * mover.length, 0.045f, 0.03f);
  hand(kPi * minutes / 30.0f, 0.82f * mover.length, 0.03f, 0.08f);
  AddKnob(faces, Vector3Add(mover.at, Vector3Scale(mover.ahead, 0.08f)), 0.08f,
          mover.cloth);
}

BoundingBox BoxOf(const Mover& mover) {
  const float far = std::max({mover.length, mover.fly, mover.drop});
  const Vector3 reach{far, far, far};
  return {Vector3Subtract(mover.at, reach), Vector3Add(mover.at, reach)};
}

// turned is in radians.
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
    building.quirks = QuirksOf(filled, terrain.Local(filled.x(), filled.z()));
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
        on_the_street = filled.house().passage() > 0.0f;
        break;
      case world::Building::kTower:
        building.half_x = building.half_z = filled.tower().radius();
        break;
      case world::Building::kWell:
        building.half_x = building.half_z = filled.well().radius();
        break;
      case world::Building::kFountain:
        building.half_x = building.half_z = filled.fountain().radius();
        break;
      case world::Building::kAutomaton:
        building.half_x = filled.automaton().across() / 2.0f;
        building.half_z = filled.automaton().deep() > 0.0f
                              ? filled.automaton().deep() / 2.0f
                              : building.half_x;
        break;
      case world::Building::kWindmill:
        building.half_x = building.half_z = filled.windmill().radius();
        break;
      case world::Building::kStall:
        building.half_x = filled.stall().width() / 2.0f;
        building.half_z = filled.stall().depth() / 2.0f;
        break;
      case world::Building::kClockTower:
        building.half_x = filled.clock_tower().width() / 2.0f;
        building.half_z = filled.clock_tower().depth() / 2.0f;
        on_the_street = filled.clock_tower().passage() > 0.0f;
        break;
      case world::Building::kLamp:
        building.half_x = building.half_z = 0.16f;
        break;
      case world::Building::kProp: {
        const Place reach = PropReach(filled.prop());
        building.half_x = reach.x;
        building.half_z = reach.z > 0.0f ? reach.z : reach.x;
        break;
      }
      case world::Building::kGatehouse:
        building.half_x =
            SpanOf(building, town) / 2.0f + filled.gatehouse().tower();
        building.half_z = filled.gatehouse().depth() / 2.0f;
        on_the_street = true;
        break;
      case world::Building::kFlag:
        building.half_x = building.half_z = 0.3f;
        break;
      case world::Building::kTree:
        building.half_x = building.half_z =
            filled.tree().has_fir()
                ? 0.75f * filled.tree().fir().radius()
                : Terrain::TrunkReach(
                      {.scale =
                           filled.tree().broadleaf().height() / kTreeHeight});
        break;
      case world::Building::KIND_NOT_SET:
        continue;
    }
    Settle(building, terrain, on_the_street);
    placed.push_back(std::move(building));
  }
  return placed;
}

// Walls stay solid. The camera moves in front of those with a box in BulksOf().
Parting::Of GivesAs(const world::Building& building) {
  switch (building.kind_case()) {
    case world::Building::kHouse:
    case world::Building::kTower:
    case world::Building::kClockTower:
    case world::Building::kGatehouse:
    case world::Building::kWindmill:
      return Parting::Of::kBuilt;
    case world::Building::kTree:
      return Parting::Of::kLeaves;
    case world::Building::kWell:
    case world::Building::kStall:
    case world::Building::kFlag:
    case world::Building::kLamp:
    case world::Building::kProp:
    case world::Building::kFountain:
    case world::Building::kAutomaton:
    case world::Building::KIND_NOT_SET:
      break;
  }
  return Parting::Of::kFurniture;
}

Townscape RaiseTown(const Terrain& terrain, const std::vector<Placed>& placed,
                    const world::Town& town) {
  Townscape townscape;
  if (terrain.town() <= 0.0f) {
    return townscape;
  }
  for (const Placed& building : placed) {
    const float span =
        building.building.has_gatehouse() ? SpanOf(building, town) : 0.0f;
    const Vector3& at = building.frame.origin;
    townscape.pieces.push_back(
        {.at = at,
         .parts = Build(building, span, town.snow(), townscape),
         .gives = GivesAs(building.building),
         .room = building.building.has_house() ? terrain.RoomWith(at.x, at.z)
                                               : -1});
  }
  const Paved paved(town.paving());
  for (std::vector<Raised> laid :
       {LayCobbles(terrain, town.paving(), paved, town.snow()),
        HangGarlands(terrain, town),
        DriftSnow(terrain, placed, paved, town.snow())}) {
    std::ranges::move(laid, std::back_inserter(townscape.pieces));
  }
  return townscape;
}

std::vector<Bulk> BulksOf(const Terrain& terrain,
                          const std::vector<Placed>& placed) {
  std::vector<Bulk> bulks;
  for (const Placed& building : placed) {
    if (building.building.has_house()) {
      const Vector3& at = building.frame.origin;
      for (Bulk bulk : BulksOfHouse(building)) {
        bulk.room = terrain.RoomWith(at.x, at.z);
        bulks.push_back(bulk);
      }
    } else if (building.building.has_clock_tower()) {
      std::ranges::copy(BulksOfClockTower(building), std::back_inserter(bulks));
    } else if (building.building.has_tower()) {
      const world::Tower& tower = building.building.tower();
      const float floor = building.frame.origin.y;
      const Bulk walls = {.at = building.frame.origin,
                          .right = building.frame.right,
                          .half_x = building.half_x,
                          .half_z = building.half_z,
                          .low = floor + building.foot,
                          .high = floor + tower.height()};
      bulks.push_back(walls);
      Bulk roof = walls;
      roof.low = walls.high;
      roof.high = walls.high + tower.roof();
      roof.lean_x = roof.half_x;
      roof.lean_z = roof.half_z;
      if (tower.roof() > 0.0f) {
        bulks.push_back(roof);
      }
    }
  }
  return bulks;
}

std::vector<Bulk> WallBulks(const Terrain& terrain) {
  constexpr float kLength = 1.5f;
  std::vector<Bulk> bulks;
  const Town& town = terrain.shape().town;
  const int count = static_cast<int>(2.0f * kPi * terrain.town() / kLength);
  const float turn = 2.0f * kPi / static_cast<float>(count);
  const auto on_wall = [&](float angle) {
    const Place at = terrain.WallAt(angle);
    return Vector3{at.x, terrain.Height(at.x, at.z), at.z};
  };
  for (int k = 0; k < count; ++k) {
    const float angle = turn * static_cast<float>(k);
    const Vector3 at = on_wall(angle);
    if (!terrain.InTheWall(at.x, at.z)) {
      continue;
    }
    const Vector3 from = on_wall(angle - 0.5f * turn);
    const Vector3 to = on_wall(angle + 0.5f * turn);
    const float length = std::hypot(to.x - from.x, to.z - from.z);
    bulks.push_back(
        {.at = at,
         .right = {(to.x - from.x) / length, 0.0f, (to.z - from.z) / length},
         .half_x = 0.55f * length,
         .half_z = 0.5f * (town.wall_in + town.wall_out),
         .low = at.y - 1.0f,
         .high = at.y + town.wall_height});
  }
  return bulks;
}

std::vector<Vector3> TreeLights(const std::vector<Placed>& placed) {
  std::vector<Vector3> lights;
  for (const Placed& building : placed) {
    const world::Building& worn = building.building;
    if (worn.has_tree() && worn.tree().has_fir() &&
        std::ranges::any_of(worn.decorations(),
                            [](const world::Decoration& decoration) {
                              return decoration.has_lights();
                            })) {
      lights.push_back(
          building.frame.At(0.0f, 0.45f * worn.tree().fir().height(), 0.0f));
    }
  }
  return lights;
}

Movers::Movers(std::vector<Mover> movers, Shader shader)
    : movers_(std::move(movers)), turned_(movers_.size(), 0.0f) {
  boxes_.reserve(movers_.size());
  for (std::size_t k = 0; k < movers_.size(); ++k) {
    turned_[k] = movers_[k].phase;
    boxes_.push_back(BoxOf(movers_[k]));
  }
  Update(0.0f, {}, 0.5f);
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
  // All 0, for the share of lamplight in world.vert. Without them the shader
  // reads what the last mesh left there.
  mesh.tangents = static_cast<float*>(MemAlloc(most_ * 4 * sizeof(float)));
  UploadMesh(&mesh, true);
  model_ = LoadModelFromMesh(mesh);
  model_.materials[0].shader = shader;
  Update(0.0f, {}, 0.5f);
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

void Movers::Update(float seconds, Vector2 wind, float day) {
  clock_ += seconds;
  // Eases over seconds, which keeps a gust from snapping the cloth round.
  const float strength = Vector2Length(wind);
  const float ease = std::min(1.0f, seconds * 0.8f);
  if (strength_ == 0.0f && strength > 0.05f) {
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
    } else if (mover.kind == Mover::Kind::kHands) {
      AddHands(faces, mover, day);
    } else if (mover.kind == Mover::Kind::kHung) {
      AddHung(faces, mover, way_, strength_, clock_);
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
  if (most_ > 0) {
    Draw(model_.materials[0].shader);
  }
}

void Movers::Draw(const Shader& shader) const {
  if (most_ == 0 || shown_ == 0) {
    return;
  }
  Material material = model_.materials[0];
  material.shader = shader;
  DrawMesh(model_.meshes[0], material, MatrixIdentity());
}

}  // namespace nanommo
