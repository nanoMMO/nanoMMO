#include "client/ui/looks/castle_print.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <vector>

#include <imgui.h>
#include <raylib.h>

#include "client/ui/looks/carve.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/woodblock.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace nanommo::looks {

namespace {

constexpr float kTau = 2.0f * std::numbers::pi_v<float>;
constexpr float kPixelsAMeter = 6.0f;
// Vertical offset on the map per meter of wall or roof height.
constexpr float kWallRise = 0.3f;
constexpr float kRoofRise = 0.8f;
constexpr float kLine = 0.55f;
// Height of the horizontal cut through a storey, in meters above its floor.
constexpr float kCutAt = 1.4f;
constexpr float kStoreyTall = 6.0f;

struct Mass {
  enum class Top { kDeck, kBridge, kLeanTo, kGableX, kGableZ, kHipped, kCone };

  Top top = Top::kDeck;
  bool round = false;
  float x0 = 0.0f;
  float z0 = 0.0f;
  float x1 = 0.0f;
  float z1 = 0.0f;
  // Meters above the courtyard.
  float eaves = 0.0f;
  float roof = 0.0f;
};

float GroundOf(const Terrain& land) {
  const Storeys::Bounds& all = land.storeys()->bounds();
  return land.Height((all.x0 + all.x1) / 2.0f, (all.z0 + all.z1) / 2.0f);
}

std::vector<Mass> MassesOf(const Terrain& land) {
  const Storeys& storeys = *land.storeys();
  const float ground = GroundOf(land);
  std::vector<Mass> masses;
  for (const Cover& cover : storeys.plan().covers) {
    // Skips the vaults of cellars.
    if (cover.eaves < ground + 1.0f) {
      continue;
    }
    Mass mass{.x0 = cover.x - cover.half_x,
              .z0 = cover.z - cover.half_z,
              .x1 = cover.x + cover.half_x,
              .z1 = cover.z + cover.half_z,
              .eaves = cover.eaves - ground,
              .roof = cover.ridge - cover.eaves};
    switch (cover.kind) {
      case Cover::Kind::kFlat:
        mass.top = Mass::Top::kLeanTo;
        break;
      case Cover::Kind::kGableX:
        mass.top = Mass::Top::kGableX;
        break;
      case Cover::Kind::kGableZ:
        mass.top = Mass::Top::kGableZ;
        break;
      case Cover::Kind::kHipped:
        mass.top = Mass::Top::kHipped;
        break;
      case Cover::Kind::kCone:
        mass.top = Mass::Top::kCone;
        mass.round = true;
        break;
    }
    masses.push_back(mass);
  }
  for (const Floor& floor : storeys.plan().floors) {
    if (floor.hole || floor.inner > 0.0f) {
      continue;
    }
    // Extends a tower to the outer radius of its landing.
    float outer = floor.outer;
    for (const Floor& other : storeys.plan().floors) {
      if (floor.round && other.round && other.middle_x == floor.middle_x &&
          other.middle_z == floor.middle_z && other.storey == floor.storey) {
        outer = std::max(outer, other.outer);
      }
    }
    Mass mass{.round = floor.round,
              .x0 = floor.round ? floor.middle_x - outer : floor.x0,
              .z0 = floor.round ? floor.middle_z - outer : floor.z0,
              .x1 = floor.round ? floor.middle_x + outer : floor.x1,
              .z1 = floor.round ? floor.middle_z + outer : floor.z1,
              .eaves = std::max(floor.high, floor.low) - ground};
    const float x = (mass.x0 + mass.x1) / 2.0f;
    const float z = (mass.z0 + mass.z1) / 2.0f;
    if (storeys.Top(x, z).value_or(0.0f) >
        std::max(floor.high, floor.low) + 0.5f) {
      continue;
    }
    if (mass.eaves < 1.0f) {
      mass.top = Mass::Top::kBridge;
      mass.eaves = 0.0f;
    }
    masses.push_back(mass);
  }
  std::ranges::sort(masses, {}, &Mass::z1);
  return masses;
}

void Outline(Woodblock& block, const Path& path, ImU32 fill) {
  Fill(block.list(), Clockwise(path), fill);
  Stroke(block.list(), path, Even(block.Wide(kLine)), kInk, true);
}

// Windows on a wall, one row per storey.
void CutWindows(Woodblock& block, float x0, float x1, float z, float eaves) {
  constexpr float kApart = 4.4f;
  const int across = static_cast<int>((x1 - x0 - 2.0f) / kApart);
  const int rows = static_cast<int>(eaves / kStoreyTall);
  for (int row = 0; row < rows; ++row) {
    const float up =
        z - (static_cast<float>(row) + 0.5f) * kStoreyTall * kWallRise;
    for (int i = 0; i < across; ++i) {
      const float x =
          (x0 + x1) / 2.0f +
          (static_cast<float>(i) - static_cast<float>(across - 1) / 2.0f) *
              kApart;
      Stroke(block.list(),
             Between(block.At(x, up - 0.5f), block.At(x, up + 0.5f), 2),
             Even(block.Wide(0.7f)), kInk);
    }
  }
}

void CutMerlons(Woodblock& block, Place from, Place to) {
  constexpr float kApart = 2.2f;
  const float long_ = std::hypot(to.x - from.x, to.z - from.z);
  const int count = std::max(static_cast<int>(long_ / kApart), 1);
  for (int i = 0; i <= count; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(count);
    const ImVec2 at =
        block.At(from.x + (to.x - from.x) * t, from.z + (to.z - from.z) * t);
    const float half = block.Wide(0.5f);
    Fill(block.list(),
         Rect({at.x - half, at.y - 1.5f * half}, {at.x + half, at.y + half}),
         kInk);
  }
}

// Roof slates, as rows of short strokes along the slope.
void CutSlates(Woodblock& block, ImVec2 a, ImVec2 b, ImVec2 c, ImVec2 d,
               ImU32 color) {
  constexpr float kApart = 2.2f;
  const float tall = std::hypot(d.x - a.x, d.y - a.y);
  const int rows = static_cast<int>(tall / block.Wide(kApart));
  const auto mix = [](ImVec2 from, ImVec2 to, float t) {
    return ImVec2{from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t};
  };
  for (int row = 1; row <= rows; ++row) {
    const float up = static_cast<float>(row) / static_cast<float>(rows + 1);
    const ImVec2 left = mix(a, d, up);
    const ImVec2 right = mix(b, c, up);
    const float wide = std::hypot(right.x - left.x, right.y - left.y);
    const int cuts = std::max(static_cast<int>(wide / block.Wide(4.5f)), 1);
    for (int i = 0; i < cuts; ++i) {
      const float step = 1.0f / static_cast<float>(cuts);
      const float from =
          (static_cast<float>(i) + (row % 2 == 0 ? 0.12f : 0.4f)) * step;
      Stroke(block.list(),
             Between(mix(left, right, from),
                     mix(left, right, std::min(from + 0.5f * step, 0.97f)), 3),
             Swelling(block.Wide(0.42f)), color);
    }
  }
}

void CutMass(Woodblock& block, const Mass& mass) {
  const float wall = mass.eaves * kWallRise;
  const float roof = mass.roof * kRoofRise;
  const float middle_x = (mass.x0 + mass.x1) / 2.0f;
  const float middle_z = (mass.z0 + mass.z1) / 2.0f;
  if (mass.top == Mass::Top::kBridge) {
    Outline(block, Rect(block.At(mass.x0, mass.z0), block.At(mass.x1, mass.z1)),
            kSheet);
    for (float z = mass.z0 + 1.6f; z < mass.z1; z += 2.4f) {
      Stroke(
          block.list(),
          Between(block.At(mass.x0 + 1.2f, z), block.At(mass.x1 - 1.2f, z), 3),
          Swelling(block.Wide(0.5f)), kInk);
    }
    return;
  }
  if (mass.round) {
    // Overhang of the roof.
    const float r = (mass.x1 - mass.x0) / 2.0f - (roof > 0.0f ? 0.9f : 0.0f);
    const float foot = middle_z + r * 0.45f;
    const float head = middle_z + r * 0.45f - wall;
    Outline(block,
            Rect(block.At(middle_x - r, head), block.At(middle_x + r, foot)),
            kSheet);
    // Shading on the side away from the light.
    for (float x = middle_x + r * 0.35f; x < middle_x + r * 0.9f; x += 1.1f) {
      Stroke(block.list(),
             Between(block.At(x, head + 0.6f), block.At(x, foot - 0.6f), 4),
             Swelling(block.Wide(0.45f)), kInk);
    }
    if (roof <= 0.0f) {
      Outline(block,
              Rect(block.At(middle_x - r - 0.7f, head - 2.4f),
                   block.At(middle_x + r + 0.7f, head)),
              kSheet);
      CutMerlons(block, {middle_x - r - 0.2f, head - 3.0f},
                 {middle_x + r + 0.2f, head - 3.0f});
      return;
    }
    const float out = (mass.x1 - mass.x0) / 2.0f + 0.7f;
    const Path cone = {block.At(middle_x, head - roof),
                       block.At(middle_x + out, head + 0.5f),
                       block.At(middle_x - out, head + 0.5f)};
    Stroke(block.list(), cone, Even(block.Wide(1.3f)), kSheet, true);
    Outline(block, cone, kInk);
    Stroke(block.list(),
           Between(block.At(middle_x - 0.5f * out, head - 0.6f),
                   block.At(middle_x - 0.08f * out, head - roof * 0.8f), 4),
           Swelling(block.Wide(0.7f)), kSheet);
    return;
  }
  const ImVec2 foot_left = block.At(mass.x0, mass.z1);
  const ImVec2 foot_right = block.At(mass.x1, mass.z1);
  const ImVec2 left = block.At(mass.x0, mass.z1 - wall);
  const ImVec2 right = block.At(mass.x1, mass.z1 - wall);
  const ImVec2 back_left = block.At(mass.x0, mass.z0 - wall);
  const ImVec2 back_right = block.At(mass.x1, mass.z0 - wall);
  switch (mass.top) {
    case Mass::Top::kDeck:
      Outline(block, {left, right, foot_right, foot_left}, kSheet);
      Outline(block, {back_left, back_right, right, left}, kSheet);
      CutMerlons(block, {mass.x0, mass.z0 - wall}, {mass.x1, mass.z0 - wall});
      CutMerlons(block, {mass.x0, mass.z1 - wall}, {mass.x1, mass.z1 - wall});
      CutMerlons(block, {mass.x0, mass.z0 - wall}, {mass.x0, mass.z1 - wall});
      CutMerlons(block, {mass.x1, mass.z0 - wall}, {mass.x1, mass.z1 - wall});
      return;
    case Mass::Top::kLeanTo:
      Outline(block, {back_left, back_right, foot_right, foot_left}, kSheet);
      CutSlates(block, foot_left, foot_right, back_right, back_left, kInk);
      return;
    case Mass::Top::kGableX: {
      const ImVec2 ridge_left = block.At(mass.x0, middle_z - wall - roof);
      const ImVec2 ridge_right = block.At(mass.x1, middle_z - wall - roof);
      Outline(block, {left, right, foot_right, foot_left}, kSheet);
      CutWindows(block, mass.x0, mass.x1, mass.z1, mass.eaves);
      Outline(block, {ridge_left, ridge_right, right, left}, kRed);
      CutSlates(block, left, right, ridge_right, ridge_left, kInk);
      return;
    }
    case Mass::Top::kGableZ: {
      const ImVec2 ridge = block.At(middle_x, mass.z1 - wall - roof);
      const ImVec2 ridge_back = block.At(middle_x, mass.z0 - wall - roof);
      Outline(block, {back_left, ridge_back, ridge, left}, kRed);
      CutSlates(block, left, back_left, ridge_back, ridge, kInk);
      Outline(block, {ridge_back, back_right, right, ridge}, kInk);
      CutSlates(block, right, back_right, ridge_back, ridge, kSheet);
      Outline(block, {left, ridge, right, foot_right, foot_left}, kSheet);
      CutWindows(block, mass.x0, mass.x1, mass.z1, mass.eaves);
      return;
    }
    case Mass::Top::kHipped: {
      const float in = std::min(mass.x1 - mass.x0, mass.z1 - mass.z0) * 0.4f;
      const float up = middle_z - wall - roof;
      const ImVec2 ridge_left = block.At(mass.x0 + in, up);
      const ImVec2 ridge_right = block.At(mass.x1 - in, up);
      Outline(block, {left, right, foot_right, foot_left}, kSheet);
      CutWindows(block, mass.x0, mass.x1, mass.z1, mass.eaves);
      Outline(block, {back_left, ridge_left, left}, kInk);
      Outline(block, {ridge_right, back_right, right}, kInk);
      Outline(block, {ridge_left, ridge_right, right, left}, kRed);
      CutSlates(block, left, right, ridge_right, ridge_left, kInk);
      return;
    }
    case Mass::Top::kBridge:
    case Mass::Top::kCone:
      return;
  }
}

Path RingPart(const Woodblock& block, float x, float z, float inner,
              float outer, float from, float sweep) {
  const int steps = std::max(static_cast<int>(40.0f * sweep), 3);
  Path path;
  for (int i = 0; i <= steps; ++i) {
    const float turn = kTau * (from + sweep * static_cast<float>(i) /
                                          static_cast<float>(steps));
    path.push_back(
        block.At(x + outer * std::cos(turn), z + outer * std::sin(turn)));
  }
  for (int i = steps; i >= 0; --i) {
    const float turn = kTau * (from + sweep * static_cast<float>(i) /
                                          static_cast<float>(steps));
    path.push_back(
        block.At(x + inner * std::cos(turn), z + inner * std::sin(turn)));
  }
  return path;
}

// Filled in wedges, since AddConcavePolyFilled() closes holes.
void FillRing(Woodblock& block, float x, float z, float inner, float outer,
              float from, float sweep, ImU32 color) {
  const int wedges = std::max(static_cast<int>(24.0f * sweep), 1);
  const float each = sweep / static_cast<float>(wedges);
  for (int i = 0; i < wedges; ++i) {
    // Overlaps the next wedge, to avoid a visible seam.
    Fill(block.list(),
         Clockwise(RingPart(block, x, z, inner, outer,
                            from + each * static_cast<float>(i) - 0.001f,
                            each + 0.002f)),
         color);
  }
}

void PaveFloor(Woodblock& block, const Floor& floor, ImU32 color) {
  if (floor.round) {
    FillRing(block, floor.middle_x, floor.middle_z, floor.inner, floor.outer,
             floor.from, floor.sweep, color);
  } else {
    Fill(block.list(),
         Rect(block.At(floor.x0, floor.z0), block.At(floor.x1, floor.z1)),
         color);
  }
}

void CutStair(Woodblock& block, const Floor& stair) {
  const Width line = Even(block.Wide(0.28f));
  if (stair.rise == Floor::Rise::kTurn) {
    const int steps = static_cast<int>(26.0f * stair.sweep);
    for (int i = 0; i <= steps; ++i) {
      const float turn =
          kTau * (stair.from + stair.sweep * static_cast<float>(i) /
                                   static_cast<float>(steps));
      Stroke(block.list(),
             Between(block.At(stair.middle_x + stair.inner * std::cos(turn),
                              stair.middle_z + stair.inner * std::sin(turn)),
                     block.At(stair.middle_x + stair.outer * std::cos(turn),
                              stair.middle_z + stair.outer * std::sin(turn)),
                     2),
             line, kInk);
    }
    return;
  }
  const bool east = stair.rise == Floor::Rise::kEast;
  const float from = east ? stair.x0 : stair.z0;
  const float to = east ? stair.x1 : stair.z1;
  for (float at = from; at <= to; at += 0.9f) {
    Stroke(block.list(),
           east ? Between(block.At(at, stair.z0), block.At(at, stair.z1), 2)
                : Between(block.At(stair.x0, at), block.At(stair.x1, at), 2),
           line, kInk);
  }
}

void CutLevel(Woodblock& block, const StoreyPlan& plan, float level) {
  const auto near = [&](float height) {
    return std::abs(height - level) < 0.7f;
  };
  for (const Floor& floor : plan.floors) {
    if (!floor.hole && (near(floor.low) || near(floor.high))) {
      PaveFloor(block, floor, kSheet);
    }
  }
  const float cut = level + kCutAt;
  const auto cuts = [&](const Obstacle& solid) {
    return solid.low < cut && solid.high > cut;
  };
  for (const Floor& floor : plan.floors) {
    if (floor.rise != Floor::Rise::kNone &&
        (near(floor.low) || near(floor.high))) {
      CutStair(block, floor);
    }
  }
  const auto fill = [&](const Obstacle& solid, ImU32 color) {
    if (solid.round) {
      FillRing(block, solid.x, solid.z, solid.inner, solid.outer, solid.from,
               solid.sweep, color);
    } else {
      Fill(block.list(),
           Rect(block.At(solid.x - solid.half_x, solid.z - solid.half_z),
                block.At(solid.x + solid.half_x, solid.z + solid.half_z)),
           color);
    }
  };
  for (const Obstacle& solid : plan.solids) {
    if (solid.whole && near(solid.low) && solid.high > level + 0.2f) {
      fill(solid, kUnder);
    }
  }
  for (const Obstacle& solid : plan.solids) {
    const bool rail = near(solid.low) && solid.high > level + 0.8f;
    if (!solid.whole && (rail || (!solid.open && cuts(solid)))) {
      fill(solid, kInk);
    }
  }
  for (const Doorway& door : plan.doorways) {
    if (door.sill < cut && door.top > cut) {
      const float half_x = door.along_x ? door.reach : door.half;
      const float half_z = door.along_x ? door.half : door.reach;
      Fill(block.list(),
           Rect(block.At(door.x - half_x, door.z - half_z),
                block.At(door.x + half_x, door.z + half_z)),
           kSheet);
    }
  }
}

}  // namespace

std::optional<float> LevelAt(const Terrain& land, Vector3 at) {
  const Storeys* storeys = land.storeys();
  if (storeys == nullptr ||
      storeys->Top(at.x, at.z).value_or(at.y) < at.y + 1.5f) {
    return std::nullopt;
  }
  const float ground = GroundOf(land);
  float level = ground;
  for (const Floor& floor : storeys->plan().floors) {
    // Skips low platforms, which belong to the ground floor.
    if (!floor.hole && floor.rise == Floor::Rise::kNone &&
        std::abs(floor.low - ground) > 1.5f &&
        std::abs(floor.low - at.y) < std::abs(level - at.y)) {
      level = floor.low;
    }
  }
  if (std::abs(level - at.y) > kStoreyTall) {
    return std::nullopt;
  }
  return level;
}

CastlePrint CutCastle(const Terrain& land, std::optional<float> level) {
  const Storeys& storeys = *land.storeys();
  const Storeys::Bounds& all = storeys.bounds();
  // Margin in meters, for the tallest tower at the north edge.
  constexpr float kRoom = 28.0f;
  CastlePrint print{
      .middle = {.x = (all.x0 + all.x1) / 2.0f, .z = (all.z0 + all.z1) / 2.0f},
      .half = std::max(all.x1 - all.x0, all.z1 - all.z0) / 2.0f + kRoom,
      .level = level};
  Woodblock block(print.middle, print.half, kPixelsAMeter, false);
  if (level) {
    CutLevel(block, storeys.plan(), *level);
  } else {
    for (const Mass& mass : MassesOf(land)) {
      CutMass(block, mass);
    }
  }
  print.sheet = block.Finish();
  return print;
}

}  // namespace nanommo::looks
