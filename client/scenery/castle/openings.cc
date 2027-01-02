#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/shade.h"
#include "client/render/steps.h"
#include "client/scenery/castle/parts.h"

namespace nanommo {

namespace {

// In meters behind the wall's face, and how much smaller the glass is.
constexpr float kDeep = 0.42f;
constexpr float kSplay = 0.1f;
constexpr float kInnerSplay = 0.3f;

// The part of an outline over the feet, from one spring of the arch to the
// other.
std::vector<Vector2> Arch(const Gap& gap) {
  std::vector<Vector2> line = gap.Outline();
  if (gap.round) {
    return line;
  }
  const float foot = std::max(gap.spring - 0.3f, gap.sill);
  line.front().y = foot;
  line.back().y = foot;
  return line;
}

// Left of a line that goes up on the left and over, which is out of the gap.
constexpr std::array<Vector2, 4> kHood = {
    {{0.02f, 0.0f}, {0.04f, 0.13f}, {0.17f, 0.17f}, {0.24f, 0.0f}}};
constexpr std::array<Vector2, 4> kBar = {
    {{-0.07f, 0.0f}, {-0.045f, 0.12f}, {0.045f, 0.12f}, {0.07f, 0.0f}}};
constexpr std::array<Vector2, 4> kThinBar = {
    {{-0.04f, 0.0f}, {-0.025f, 0.07f}, {0.025f, 0.07f}, {0.04f, 0.0f}}};

std::vector<Vector2> Circle(Vector2 middle, float radius, int sides) {
  std::vector<Vector2> line;
  for (int k = 0; k < sides; ++k) {
    // The way that leaves the ring's outside on the left.
    const float turn =
        -2.0f * PI * static_cast<float>(k) / static_cast<float>(sides);
    line.push_back({middle.x + radius * std::cos(turn),
                    middle.y + radius * std::sin(turn)});
  }
  return line;
}

// Mullions and what they carry in the head of the window, so far out.
void AddTracery(Masonry& masonry, const WallFrame& frame, const Gap& glass,
                CastleOpening::Kind kind, float out, const Skin& skin) {
  const auto bars = [&](const std::vector<Vector2>& line, bool closed,
                        bool thin) {
    std::array<Vector2, 4> profile = thin ? kThinBar : kBar;
    for (Vector2& point : profile) {
      point.y = out + point.y;
    }
    AddMould(masonry, frame, line, closed, profile, skin);
  };
  const float wide = 2.0f * glass.half;
  if (glass.round) {
    // A wheel, whose spokes end in arches.
    const Vector2 middle{glass.middle, (glass.sill + glass.top) / 2.0f};
    const float radius = glass.half;
    const int spokes = radius > 2.2f ? 12 : 8;
    bars(Circle(middle, 0.24f * radius, 12), true, false);
    bars(Circle(middle, 0.66f * radius, 24), true, false);
    for (int k = 0; k < spokes; ++k) {
      const float turn =
          2.0f * PI * static_cast<float>(k) / static_cast<float>(spokes);
      const auto at = [&](float far, float angle) {
        return Vector2{middle.x + far * radius * std::cos(angle),
                       middle.y + far * radius * std::sin(angle)};
      };
      bars({at(0.24f, turn), at(0.66f, turn)}, false, false);
      const float half = PI / static_cast<float>(spokes);
      bars({at(0.66f, turn - half), at(0.8f, turn - 0.8f * half),
            at(0.93f, turn), at(0.8f, turn + 0.8f * half),
            at(0.66f, turn + half)},
           false, true);
      bars(Circle(at(0.45f, turn + half), 0.085f * radius, 8), true, true);
    }
    return;
  }
  if (kind == CastleOpening::Kind::kCross) {
    bars({{glass.middle, glass.sill}, {glass.middle, glass.top}}, false, false);
    const float across = std::lerp(glass.sill, glass.top, 0.62f);
    bars({{glass.middle - glass.half, across},
          {glass.middle + glass.half, across}},
         false, false);
    return;
  }
  if (kind != CastleOpening::Kind::kLancet || wide < 1.0f) {
    return;
  }
  // Two lights under a ring, or four in pairs under a greater one.
  const auto pair = [&](float middle, float half, float spring, float ring) {
    bars({{middle, glass.sill}, {middle, spring}}, false, half < 0.7f);
    const float rise = 0.9f * half;
    for (const float side : {-1.0f, 1.0f}) {
      const Gap light{.middle = middle + side * half / 2.0f,
                      .half = half / 2.0f,
                      .sill = glass.sill,
                      .spring = spring,
                      .top = spring + rise};
      std::vector<Vector2> head = Arch(light);
      head.erase(head.begin());
      head.pop_back();
      bars(head, false, half < 0.7f);
    }
    if (ring > 0.12f) {
      bars(Circle({middle, spring + rise + 0.72f * ring}, ring, 10), true,
           half < 0.7f);
    }
  };
  const float half = glass.half;
  if (wide > 2.3f) {
    const float spring = glass.spring - 0.35f * half;
    bars({{glass.middle, glass.sill}, {glass.middle, spring}}, false, false);
    pair(glass.middle - half / 2.0f, half / 2.0f - 0.03f, spring - 0.3f, 0.2f);
    pair(glass.middle + half / 2.0f, half / 2.0f - 0.03f, spring - 0.3f, 0.2f);
    for (const float side : {-1.0f, 1.0f}) {
      const Gap light{.middle = glass.middle + side * half / 2.0f,
                      .half = half / 2.0f,
                      .sill = glass.sill,
                      .spring = spring,
                      .top = spring + 0.95f * half};
      std::vector<Vector2> head = Arch(light);
      head.erase(head.begin());
      head.pop_back();
      bars(head, false, false);
    }
    const float ring = 0.36f * half;
    const Vector2 heart{glass.middle, spring + 0.95f * half + 0.62f * ring};
    bars(Circle(heart, ring, 14), true, false);
    for (int k = 0; k < 4; ++k) {
      const float turn = PI / 4.0f + PI / 2.0f * static_cast<float>(k);
      bars({heart,
            {heart.x + ring * std::cos(turn), heart.y + ring * std::sin(turn)}},
           false, true);
    }
    for (const float up : Steps(glass.sill + 1.6f, spring - 0.5f, 1.6f)) {
      bars({{glass.middle - half, up}, {glass.middle + half, up}}, false, true);
    }
    return;
  }
  pair(glass.middle, half, glass.spring - 0.1f * half, 0.26f * half);
}

}  // namespace

Skin Glazed(Stuff stuff, const Gap& glass, CastleOpening::Kind kind,
            uint32_t seed) {
  constexpr int kKinds = 80;
  const auto byte = [](float share) {
    return static_cast<unsigned char>(
        std::clamp(std::lround(255.0f * share), 0L, 255L));
  };
  const int nth = glass.round ? 2 : kind == CastleOpening::Kind::kCross ? 1 : 0;
  const int design = static_cast<int>(Dice(seed, 0, 1) * kKinds);
  return {
      .stuff = stuff,
      .tint = {byte(glass.half / 4.0f), byte((glass.top - glass.sill) / 16.0f),
               static_cast<unsigned char>(kKinds * nth + design), 255}};
}

Gap GapOf(const CastleOpening& opening) {
  Gap gap{.middle = opening.at,
          .half = opening.width / 2.0f,
          .sill = opening.sill,
          .spring = opening.top,
          .top = opening.top};
  switch (opening.kind) {
    case CastleOpening::Kind::kLancet:
      gap.spring = opening.top - 0.9f * opening.width;
      break;
    case CastleOpening::Kind::kSlit:
      gap.spring = opening.top - 0.8f * opening.width;
      break;
    case CastleOpening::Kind::kRose:
      gap.round = true;
      break;
    case CastleOpening::Kind::kCross:
      break;
    default: {
      // Over the doorway that walkers fit through.
      const float rise = 0.62f * opening.width;
      gap.top = opening.top + 0.2f + 0.12f * opening.width;
      gap.spring = gap.top - rise;
      break;
    }
  }
  return gap;
}

Gap GapOf(const CastleOpening& opening, float radius) {
  Gap gap = GapOf(opening);
  gap.middle = opening.at * 2.0f * PI * radius;
  return gap;
}

WallFrame FaceOf(const CastleWall& wall, bool left) {
  const float length = wall.length();
  const Vector3 along{(wall.to.x - wall.from.x) / length, 0.0f,
                      (wall.to.z - wall.from.z) / length};
  // North of a wall that goes east.
  Vector3 out{along.z, 0.0f, -along.x};
  if (!left) {
    out = Vector3Negate(out);
  }
  const float half = wall.thickness / 2.0f;
  return WallFrame::Flat(
      {wall.from.x + out.x * half, 0.0f, wall.from.z + out.z * half}, along,
      out);
}

void DressWindow(Works& works, const Quarry& quarry, const WallFrame& frame,
                 const CastleOpening& opening, const Gap& gap, uint32_t seed) {
  const bool great = opening.width > 2.3f;
  const bool slit = opening.kind == CastleOpening::Kind::kSlit;
  const Gap glass = gap.Inside(slit ? 0.16f : kSplay);
  Skin splay = quarry.trim;
  splay.head = 0.6f;
  AddReveal(works.main, frame, gap, glass, 0.0f, -kDeep, splay);
  const Skin pane =
      slit ? quarry.dark : Glazed(Stuff::kStained, glass, opening.kind, seed);
  const int from = works.main.corners();
  AddPane(works.main, frame, glass, -kDeep, pane);
  // Some of the rooms are dark at night.
  const float awake = Dice(seed, 0, 2);
  works.main.Shine(from, gap.round || great ? 1.15f
                         : awake < 0.62f    ? 0.65f + 0.8f * awake
                                            : 0.1f);
  Masonry& tracery = great ? works.main : works.fine;
  AddTracery(tracery, frame, glass, opening.kind, -kDeep, quarry.trim);
  if (slit) {
    return;
  }
  Masonry& hood = great ? works.main : works.fine;
  if (gap.round) {
    AddMould(works.main, frame,
             Circle({gap.middle, (gap.sill + gap.top) / 2.0f}, gap.half, 28),
             true,
             std::vector<Vector2>{
                 {0.0f, 0.0f}, {0.03f, 0.2f}, {0.26f, 0.24f}, {0.36f, 0.0f}},
             quarry.trim);
    return;
  }
  if (opening.kind == CastleOpening::Kind::kCross) {
    // A label over the top with the ends turned down.
    const float up = gap.top + 0.02f;
    const float out = gap.half + 0.06f;
    AddMould(hood, frame,
             std::vector<Vector2>{{gap.middle - out, up - 0.45f},
                                  {gap.middle - out, up},
                                  {gap.middle + out, up},
                                  {gap.middle + out, up - 0.45f}},
             false, kHood, quarry.trim);
  } else {
    AddMould(hood, frame, Arch(gap), false, kHood, quarry.trim);
  }
  const float out = gap.half + 0.16f;
  AddMould(works.fine, frame,
           std::vector<Vector2>{{gap.middle - out, gap.sill},
                                {gap.middle + out, gap.sill}},
           false,
           std::vector<Vector2>{
               {-0.2f, 0.0f}, {-0.12f, 0.17f}, {-0.03f, 0.17f}, {0.04f, 0.0f}},
           quarry.trim);
}

void DressInside(Masonry& masonry, const Quarry& quarry, const WallFrame& frame,
                 const CastleOpening& opening, const Gap& gap, float thickness,
                 uint32_t seed) {
  const bool slit = opening.kind == CastleOpening::Kind::kSlit;
  const Gap glass = gap.Inside(slit ? 0.16f : kSplay);
  const Gap wide = gap.Inside(-(slit ? 0.35f : kInnerSplay));
  const float deep = thickness - kDeep - 0.02f;
  Skin splay = quarry.trim;
  AddReveal(masonry, frame, wide, glass, 0.0f, -deep, splay);
  Skin pane = Glazed(Stuff::kStainedPane, glass, opening.kind, seed);
  if (slit) {
    pane = quarry.pane;
    pane.tint = {200, 214, 226, 255};
  }
  AddPane(masonry, frame, glass, -deep, pane);
  if (!slit) {
    AddTracery(masonry, frame, glass, opening.kind, -deep, quarry.trim);
  }
}

void DressArch(Works& works, const Quarry& quarry, const WallFrame& frame,
               const Gap& gap) {
  std::vector<Vector2> line = gap.Outline();
  AddMould(works.main, frame, line, false,
           std::vector<Vector2>{{-0.02f, 0.0f},
                                {0.0f, 0.07f},
                                {0.12f, 0.12f},
                                {0.2f, 0.06f},
                                {0.32f, 0.16f},
                                {0.42f, 0.0f}},
           quarry.trim);
}

void AddPassage(Works& works, const Quarry& quarry, const Doorway& door,
                castle::Door::Kind kind) {
  const float deep = door.reach - Storeys::kBody - 0.05f;
  const int main_from = works.main.corners();
  const int fine_from = works.fine.corners();
  const Vector3 along =
      door.along_x ? Vector3{0.0f, 0.0f, 1.0f} : Vector3{1.0f, 0.0f, 0.0f};
  const Vector3 out =
      door.along_x ? Vector3{1.0f, 0.0f, 0.0f} : Vector3{0.0f, 0.0f, 1.0f};
  // From the middle of the way through.
  const WallFrame frame = WallFrame::Flat({door.x, 0.0f, door.z}, along, out);
  const Gap gap = GapOf({.kind = CastleOpening::Kind::kArch,
                         .at = 0.0f,
                         .width = 2.0f * door.half,
                         .sill = door.sill + 0.02f,
                         .top = door.top});
  Skin sides = quarry.stone;
  sides.tint = Shade(sides.tint, 0.92f);
  // Over the moldings of the walls that it goes through.
  Gap lined = gap;
  lined.half -= 0.03f;
  lined.top -= 0.03f;
  AddReveal(works.main, frame, lined, lined, deep, -deep, sides);
  // Worn in the middle, over the floors on both sides.
  const auto step = [&](float u, float o) {
    return frame.At(u, door.sill + 0.03f, o);
  };
  Skin worn = quarry.flags;
  worn.tint = Shade(worn.tint, 1.08f);
  works.main.AddFlat(step(-gap.half, -deep), step(gap.half, -deep),
                     step(gap.half, deep), step(-gap.half, deep),
                     {0.0f, 1.0f, 0.0f}, worn);
  if (kind == castle::Door::WOOD) {
    // Folded back against the sides of the way through.
    const float leaf = std::min(gap.half, 2.0f * deep - 0.1f);
    const float spring = gap.spring;
    for (const float side : {-1.0f, 1.0f}) {
      const float u = side * (gap.half - 0.07f);
      const Vector3 low = frame.At(u, door.sill, -deep + 0.08f + leaf / 2.0f);
      const float half = (spring - door.sill) / 2.0f;
      const float yaw = door.along_x ? 0.0f : PI / 2.0f;
      AddBox(works.main, {low.x, door.sill + half + 0.04f, low.z},
             {leaf / 2.0f, half, 0.05f}, yaw, quarry.wood);
      for (const float up : {0.22f, 0.5f, 0.8f}) {
        AddBox(works.fine, {low.x, std::lerp(door.sill, spring, up), low.z},
               {leaf / 2.0f - 0.03f, 0.05f, 0.065f}, yaw, quarry.iron);
      }
      const Vector3 ring =
          frame.At(u - side * 0.08f, std::lerp(door.sill, spring, 0.5f),
                   -deep + 0.08f + 0.86f * leaf);
      AddBox(works.fine, ring, {0.05f, 0.08f, 0.05f}, yaw, quarry.iron);
    }
  }
  if (kind == castle::Door::PORTCULLIS) {
    const float foot = gap.spring - 0.2f;
    for (const float u : Steps(-gap.half + 0.2f, gap.half, 0.42f)) {
      const float head = gap.High(u);
      if (head > foot + 0.1f) {
        AddBeam(works.main, frame.At(u, foot, 0.2f * deep),
                frame.At(u, head, 0.2f * deep), 0.05f, 0.05f, quarry.iron);
        AddLathe(works.fine, frame.At(u, foot - 0.22f, 0.2f * deep),
                 std::vector<Vector2>{{0.0f, 0.0f}, {0.06f, 0.22f}}, 5, false,
                 quarry.iron);
      }
    }
    for (const float up : Steps(foot + 0.3f, gap.top, 0.45f)) {
      float half = 0.0f;
      for (const float u : Steps(0.0f, gap.half, 0.05f)) {
        half = gap.High(u) > up ? u : half;
      }
      AddBeam(works.main, frame.At(-half, up, 0.2f * deep),
              frame.At(half, up, 0.2f * deep), 0.045f, 0.045f, quarry.iron);
    }
  }
  // Under a roof, as the rooms are.
  constexpr float kSky = 0.62f;
  constexpr float kTorches = 0.3f;
  for (int k = main_from; k < works.main.corners(); ++k) {
    works.main.Light(k, kSky, kTorches);
  }
  for (int k = fine_from; k < works.fine.corners(); ++k) {
    works.fine.Light(k, kSky, kTorches);
  }
}

}  // namespace nanommo
