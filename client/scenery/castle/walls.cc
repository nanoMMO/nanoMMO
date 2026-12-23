#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/steps.h"
#include "client/scenery/castle/parts.h"

namespace nanommo {

namespace {

constexpr float kUnderground = 1.5f;
constexpr float kPlinth = 0.28f;

constexpr std::array<Vector2, 3> kPlinthProfile = {
    {{-1.6f, kPlinth}, {0.95f, kPlinth}, {1.3f, 0.0f}}};
constexpr std::array<Vector2, 4> kString = {
    {{-0.12f, 0.0f}, {-0.02f, 0.14f}, {0.12f, 0.14f}, {0.22f, 0.0f}}};
constexpr std::array<Vector2, 5> kCornice = {{{-0.62f, 0.0f},
                                              {-0.42f, 0.14f},
                                              {-0.1f, 0.3f},
                                              {0.14f, 0.34f},
                                              {0.16f, 0.0f}}};

void Course(Masonry& masonry, const WallFrame& frame, float u0, float u1,
            float v, std::span<const Gap> gaps,
            std::span<const Vector2> profile, const Skin& skin) {
  for (const Vector2& run : Runs(u0, u1, v, gaps)) {
    AddMould(masonry, frame, std::vector<Vector2>{{run.x, v}, {run.y, v}},
             false, profile, skin);
  }
}

void Corbels(Masonry& masonry, const WallFrame& frame, float u0, float u1,
             float v, float apart, const Skin& skin) {
  const int count = std::max(1, static_cast<int>((u1 - u0) / apart));
  for (int k = 0; k < count; ++k) {
    const float u = std::lerp(
        u0, u1, (static_cast<float>(k) + 0.5f) / static_cast<float>(count));
    AddMould(masonry, frame,
             std::vector<Vector2>{{u - 0.13f, v}, {u + 0.13f, v}}, false,
             std::vector<Vector2>{
                 {-0.38f, 0.0f}, {-0.3f, 0.12f}, {0.0f, 0.26f}, {0.02f, 0.0f}},
             skin);
  }
}

// Longer and shorter ones by turns, up a wing's corner.
void Quoins(Masonry& masonry, Vector3 corner, float side_x, float side_z,
            float low, float high, const Skin& skin, uint32_t seed) {
  constexpr float kTall = 0.44f;
  const int count = static_cast<int>((high - low) / kTall);
  for (int k = 0; k < count; ++k) {
    const bool wide = k % 2 == 0;
    const float x = wide ? 1.0f : 0.56f;
    const float z = wide ? 0.56f : 1.0f;
    constexpr float kOut = 0.045f;
    Skin block = skin;
    block.tint = Tinted(skin.tint, 0.86f + 0.26f * Dice(seed, k, 1));
    AddBox(masonry,
           {corner.x + side_x * (x / 2.0f - kOut),
            low + (static_cast<float>(k) + 0.5f) * kTall,
            corner.z + side_z * (z / 2.0f - kOut)},
           {x / 2.0f, kTall / 2.0f - 0.012f, z / 2.0f}, 0.0f, block);
  }
}

struct Slope {
  Vector3 eave;
  Vector3 along;
  float length;
  // From the eave to the ridge.
  Vector3 up;
};

void AddSlope(Masonry& masonry, const Slope& slope, const Skin& skin,
              uint32_t seed, float shrink = 0.0f) {
  const int across = std::max(2, static_cast<int>(slope.length / 2.4f));
  constexpr int kRows = 4;
  const float tall = Vector3Length(slope.up);
  const Vector3 out =
      Vector3Normalize(Vector3CrossProduct(slope.along, slope.up));
  const Vector3 facing = out.y < 0.0f ? Vector3Negate(out) : out;
  const auto place = [&](int i, int j) {
    const float up = static_cast<float>(j) / kRows;
    const float in = shrink * up;
    const float share = static_cast<float>(i) / static_cast<float>(across);
    const float u = std::lerp(in, slope.length - in, share);
    Vector3 at =
        Vector3Add(Vector3Add(slope.eave, Vector3Scale(slope.along, u)),
                   Vector3Scale(slope.up, up));
    // Old timbers under it, which have sunk between the walls.
    const bool edge = i == 0 || i == across;
    if (!edge) {
      at.y -= 0.1f * std::sin(PI * share) +
              0.09f * Dice(seed, i, 40 + (j == kRows ? 9 : j));
    }
    return Masonry::Corner{
        at, facing, {u + skin.shift.x, tall * up + skin.shift.y}, skin.tint};
  };
  for (int j = 0; j < kRows; ++j) {
    for (int i = 0; i < across; ++i) {
      masonry.Add(place(i, j), place(i + 1, j), place(i + 1, j + 1),
                  place(i, j + 1), skin.stuff);
    }
  }
}

}  // namespace

Quarry::Quarry(const castle::Look& look) {
  const auto skin = [](Stuff stuff, uint32_t color) {
    return Skin{.stuff = stuff, .tint = GetColor(color)};
  };
  stone = skin(Stuff::kAshlar, look.stone());
  trim = skin(Stuff::kTrim, look.trim());
  flags = skin(Stuff::kFlags, look.flags());
  slate = skin(Stuff::kSlate, look.slate());
  wood = skin(Stuff::kWood, look.wood());
  plaster = skin(Stuff::kPlaster, look.plaster());
  glass = skin(Stuff::kGlass, look.glass());
  pane = skin(Stuff::kPane, 0xCFD8CCFF);
  cloth = skin(Stuff::kCloth, look.cloth());
  gold = skin(Stuff::kMetal, look.gold());
  iron = skin(Stuff::kMetal, 0x24262BFF);
  leaf = skin(Stuff::kLeaf, look.ivy());
  rock = skin(Stuff::kRock, look.cool());
  dark = skin(Stuff::kDark, 0x0A0A0CFF);
  flame = skin(Stuff::kFlame, 0xFFA848FF);
  books = skin(Stuff::kBooks, look.wood());
  water = skin(Stuff::kWater, 0x2C4A52FF);
}

void AddRoof(Works& works, const Quarry& quarry, const castle::Castle& castle,
             const castle::Wing& wing) {
  if (wing.roof() == castle::Wing::WALK) {
    return;
  }
  const float eaves = EavesOf(castle, wing);
  const float ridge = eaves + wing.rise();
  const float x0 = castle.x() + wing.in().x0();
  const float z0 = castle.z() + wing.in().z0();
  const float x1 = castle.x() + wing.in().x1();
  const float z1 = castle.z() + wing.in().z1();
  const auto seed = static_cast<uint32_t>(
      static_cast<int32_t>(1000.0f + x0 * 31.0f + z0 * 17.0f));
  constexpr float kOver = 0.55f;
  if (wing.roof() == castle::Wing::HIPPED) {
    const float half = std::min(x1 - x0, z1 - z0) / 2.0f;
    const float drop = kOver * wing.rise() / half;
    const float low = eaves - drop;
    const float up = wing.rise() + drop;
    const float in = half + kOver;
    AddSlope(works.main,
             {{x0 - kOver, low, z0 - kOver},
              {1, 0, 0},
              x1 - x0 + 2 * kOver,
              {0, up, in}},
             quarry.slate, seed, in);
    AddSlope(works.main,
             {{x0 - kOver, low, z1 + kOver},
              {1, 0, 0},
              x1 - x0 + 2 * kOver,
              {0, up, -in}},
             quarry.slate, seed + 1, in);
    AddSlope(works.main,
             {{x0 - kOver, low, z0 - kOver},
              {0, 0, 1},
              z1 - z0 + 2 * kOver,
              {in, up, 0}},
             quarry.slate, seed + 2, in);
    AddSlope(works.main,
             {{x1 + kOver, low, z0 - kOver},
              {0, 0, 1},
              z1 - z0 + 2 * kOver,
              {-in, up, 0}},
             quarry.slate, seed + 3, in);
    return;
  }
  // In its own way along the ridge and across it.
  const bool east = wing.roof() == castle::Wing::GABLE_EAST;
  const float half = (east ? z1 - z0 : x1 - x0) / 2.0f;
  const float length = east ? x1 - x0 : z1 - z0;
  const Vector3 along = east ? Vector3{1, 0, 0} : Vector3{0, 0, 1};
  const Vector3 across = east ? Vector3{0, 0, 1} : Vector3{1, 0, 0};
  const Vector3 middle = east ? Vector3{x0, 0, (z0 + z1) / 2.0f}
                              : Vector3{(x0 + x1) / 2.0f, 0, z0};
  const float drop = kOver * wing.rise() / half;
  const auto at = [&](float u, float out, float y) {
    return Vector3{middle.x + along.x * u + across.x * out, y,
                   middle.z + along.z * u + across.z * out};
  };
  constexpr float kEnd = 0.35f;
  for (const float side : {-1.0f, 1.0f}) {
    AddSlope(works.main,
             {at(kEnd, side * (half + kOver), eaves - drop), along,
              length - 2.0f * kEnd,
              Vector3Add(Vector3Scale(across, -side * (half + kOver)),
                         {0.0f, wing.rise() + drop, 0.0f})},
             quarry.slate, seed + (side > 0.0f ? 7 : 3));
    // The board along the eave.
    const Vector3 a = at(kEnd, side * (half + kOver), eaves - drop);
    const Vector3 b = at(length - kEnd, side * (half + kOver), eaves - drop);
    const Vector3 down{0.0f, -0.28f, 0.0f};
    works.main.AddFlat(a, b, Vector3Add(b, down), Vector3Add(a, down),
                       Vector3Scale(across, side), quarry.wood);
    works.main.AddFlat(Vector3Add(a, down), Vector3Add(b, down),
                       at(length - kEnd, side * half, eaves - drop - 0.28f),
                       at(kEnd, side * half, eaves - drop - 0.28f),
                       {0.0f, -1.0f, 0.0f}, quarry.wood);
  }
  AddBeam(works.main, at(kEnd, 0.0f, ridge + 0.02f),
          at(length - kEnd, 0.0f, ridge - 0.02f), 0.16f, 0.14f, quarry.slate);
  for (const float u : Steps(3.0f, length - 2.0f, 2.2f)) {
    AddLathe(works.fine, at(u, 0.0f, ridge + 0.08f),
             std::vector<Vector2>{{0.07f, 0.0f}, {0.1f, 0.2f}, {0.0f, 0.42f}},
             5, false, quarry.slate);
  }

  const auto height_at = [&](float out) {
    return ridge - wing.rise() * out / half;
  };
  for (int k = 0; k < wing.dormers(); ++k) {
    const float u = length * (static_cast<float>(k) + 0.5f) /
                    static_cast<float>(wing.dormers());
    for (const float side : {-1.0f, 1.0f}) {
      constexpr float kWide = 0.95f;
      constexpr float kTall = 1.9f;
      constexpr float kPeak = 1.25f;
      const float front = 0.76f * half;
      const float base = height_at(front);
      const Vector3 out = Vector3Scale(across, side);
      const WallFrame frame =
          WallFrame::Flat(at(u, side * front, 0.0f), along, out);
      const Gap window{.half = 0.55f,
                       .sill = base + 0.55f,
                       .spring = base + 1.7f,
                       .top = base + 1.7f};
      AddFace(works.main, frame,
              {.u0 = -kWide,
               .u1 = kWide,
               .v0 = base - 0.3f,
               .v1 = base + kTall,
               .gaps = {window},
               .crest = {{-kWide, base + kTall},
                         {0.0f, base + kTall + kPeak},
                         {kWide, base + kTall}}},
              quarry.plaster);
      Skin pane = quarry.glass;
      pane.tint = Tinted(pane.tint, 0.7f + 0.5f * Dice(seed, k, 71));
      const int from = works.main.corners();
      AddPane(works.main, frame, window, -0.12f, pane);
      works.main.Shine(from, Dice(seed, k, 72) < 0.6f ? 1.0f : 0.1f);
      for (const float edge : {-kWide, 0.0f, kWide}) {
        AddBox(works.fine, frame.At(edge, base + kTall / 2.0f, 0.03f),
               {edge == 0.0f ? 0.04f : 0.1f, kTall / 2.0f, 0.1f},
               std::atan2(out.x, out.z), quarry.wood);
      }
      const auto back = [&](float y) {
        return half * (ridge - y) / wing.rise();
      };
      const float peak = base + kTall + kPeak;
      for (const float edge : {-1.0f, 1.0f}) {
        const float eave_y = base + kTall - 0.2f;
        const Vector3 a =
            at(u + edge * (kWide + 0.2f), side * (front + 0.3f), eave_y);
        const Vector3 b = at(u, side * (front + 0.3f), peak + 0.06f);
        const Vector3 c = at(u, side * back(peak), peak + 0.06f);
        const Vector3 d =
            at(u + edge * (kWide + 0.2f), side * back(eave_y), eave_y);
        works.main.AddFlat(a, b, c, d,
                           Vector3Add(Vector3Scale(along, edge), {0, 1, 0}),
                           quarry.slate);
        works.main.AddFlat(
            at(u + edge * kWide, side * front, base),
            at(u + edge * kWide, side * front, base + kTall),
            at(u + edge * kWide, side * back(base + kTall), base + kTall),
            Vector3Scale(along, edge), quarry.plaster);
      }
    }
  }
  for (int k = 0; k < wing.chimneys(); ++k) {
    const float u = length *
                    (static_cast<float>(k) + 0.3f + 0.4f * Dice(seed, k, 81)) /
                    static_cast<float>(wing.chimneys());
    const float side = k % 2 == 0 ? 1.0f : -1.0f;
    const Vector3 foot = at(u, side * 1.5f, 0.0f);
    const float top = ridge + 2.0f + Dice(seed, k, 82);
    const float low = height_at(2.4f) - 0.4f;
    const Vector3 half_size =
        east ? Vector3{0.95f, 0, 0.6f} : Vector3{0.6f, 0, 0.95f};
    const auto box = [&](float from, float to, float grow, const Skin& skin) {
      AddBox(works.main, {foot.x, (from + to) / 2.0f, foot.z},
             {half_size.x + grow, (to - from) / 2.0f, half_size.z + grow}, 0.0f,
             skin);
    };
    box(low, top, 0.0f, quarry.stone);
    box(top - 0.5f, top - 0.32f, 0.1f, quarry.trim);
    box(top - 0.12f, top + 0.08f, 0.14f, quarry.trim);
    for (const float pot : {-0.6f, 0.0f, 0.6f}) {
      AddLathe(works.fine, at(u + (pot * 0.95f), side * 1.5f, top + 0.08f),
               std::vector<Vector2>{{0.17f, 0.0f},
                                    {0.13f, 0.5f},
                                    {0.17f, 0.55f},
                                    {0.17f, 0.66f},
                                    {0.0f, 0.62f}},
               7, true, {.stuff = Stuff::kTrim, .tint = {150, 92, 66, 255}});
    }
  }
}

void AddWing(Works& works, const Quarry& quarry, const castle::Castle& castle,
             const CastlePlan& plan, int index) {
  const castle::Wing& wing = castle.wings(index);
  const float eaves = EavesOf(castle, wing);
  const float foot = plan.ground - kUnderground;
  const auto seed = static_cast<uint32_t>(300 + index * 40);
  int side = 0;
  for (const CastleWall& wall : plan.walls) {
    if (wall.wing != index) {
      continue;
    }
    // North, east, south and west, and the long ones have the corners.
    const bool corners = side % 2 == 0;
    const WallFrame frame = FaceOf(wall, true);
    const float length = wall.length();
    const float u0 = corners ? 0.0f : -wall.thickness;
    const float u1 = length + (corners ? 0.0f : wall.thickness);
    std::vector<Gap> gaps;
    for (const CastleOpening& opening : wall.openings) {
      if (opening.top > foot) {
        gaps.push_back(GapOf(opening));
      }
    }
    const bool along_x = wall.from.z == wall.to.z;
    const bool gable = (wing.roof() == castle::Wing::GABLE_EAST && !along_x) ||
                       (wing.roof() == castle::Wing::GABLE_SOUTH && along_x);
    FaceShape shape{.u0 = u0,
                    .u1 = u1,
                    .v0 = foot,
                    .v1 = eaves,
                    .gaps = gaps,
                    .step_u = 2.6f,
                    .step_v = 2.6f};
    const float middle = (u0 + u1) / 2.0f;
    const float peak = eaves + wing.rise() + 0.55f;
    if (gable) {
      shape.crest = {{u0, eaves + 0.4f}, {middle, peak}, {u1, eaves + 0.4f}};
    }
    Skin skin = quarry.stone;
    skin.shift = {13.7f * static_cast<float>(side + 4 * index), 0.0f};
    AddFace(works.main, frame, shape, skin);
    const float grow = corners ? kPlinth : 0.0f;
    Course(works.main, frame, u0 - grow, u1 + grow, plan.ground, gaps,
           kPlinthProfile, quarry.stone);
    const float past = corners ? 0.14f : 0.0f;
    if (wing.hall() > 0.0f) {
      Course(works.main, frame, u0 - past, u1 + past,
             plan.ground + 0.4f * wing.hall(), gaps, kString, quarry.trim);
    } else {
      for (int storey = 1; storey < wing.lowest() + wing.floors(); ++storey) {
        Course(works.main, frame, u0 - past, u1 + past,
               FloorOf(castle, storey) - 0.1f, gaps, kString, quarry.trim);
      }
    }
    if (gable) {
      AddMould(works.main, frame,
               std::vector<Vector2>{{u0 - 0.05f, eaves + 0.35f},
                                    {middle, peak},
                                    {u1 + 0.05f, eaves + 0.35f}},
               false,
               std::vector<Vector2>{{-0.7f, -0.72f},
                                    {0.02f, -0.78f},
                                    {0.24f, -0.72f},
                                    {0.3f, -0.3f},
                                    {0.24f, 0.16f},
                                    {-0.02f, 0.2f},
                                    {-0.06f, 0.0f}},
               quarry.trim);
      for (const float end : {u0 + 0.2f, u1 - 0.2f}) {
        const Vector3 at = frame.At(end, eaves + 0.25f, -0.28f);
        AddBox(works.main, at, {0.62f, 0.45f, 0.62f}, 0.0f, quarry.trim);
        AddLathe(works.main, {at.x, at.y + 0.45f, at.z},
                 std::vector<Vector2>{{0.4f, 0.0f}, {0.3f, 0.5f}, {0.0f, 2.1f}},
                 4, false, quarry.trim, 0.125f);
      }
      AddLathe(works.main, frame.At(middle, peak + 0.15f, -0.28f),
               std::vector<Vector2>{{0.24f, 0.0f},
                                    {0.12f, 0.35f},
                                    {0.26f, 0.6f},
                                    {0.26f, 0.8f},
                                    {0.08f, 1.0f},
                                    {0.0f, 1.9f}},
               6, false, quarry.trim);
    } else {
      const float out = corners ? 0.34f : 0.0f;
      AddMould(works.main, frame,
               std::vector<Vector2>{{u0 - out, eaves}, {u1 + out, eaves}},
               false, kCornice, quarry.trim);
      Corbels(works.fine, frame, u0 + 0.5f, u1 - 0.5f, eaves - 0.5f, 0.85f,
              quarry.trim);
    }
    for (std::size_t k = 0; k < wall.openings.size(); ++k) {
      const CastleOpening& opening = wall.openings[k];
      const Gap gap = GapOf(opening);
      if (opening.top <= foot) {
        continue;
      }
      if (opening.window()) {
        DressWindow(works, quarry, frame, opening, gap,
                    seed + 100 * static_cast<uint32_t>(side) +
                        static_cast<uint32_t>(k));
      } else {
        DressArch(works, quarry, frame, gap);
      }
    }
    ++side;
  }
  const float x0 = castle.x() + wing.in().x0();
  const float z0 = castle.z() + wing.in().z0();
  const float x1 = castle.x() + wing.in().x1();
  const float z1 = castle.z() + wing.in().z1();
  const float low = plan.ground + 1.3f;
  const float high = eaves - 0.5f;
  Quoins(works.fine, {x0, 0, z0}, 1.0f, 1.0f, low, high, quarry.trim, seed + 1);
  Quoins(works.fine, {x1, 0, z0}, -1.0f, 1.0f, low, high, quarry.trim,
         seed + 2);
  Quoins(works.fine, {x0, 0, z1}, 1.0f, -1.0f, low, high, quarry.trim,
         seed + 3);
  Quoins(works.fine, {x1, 0, z1}, -1.0f, -1.0f, low, high, quarry.trim,
         seed + 4);
}

void AddRafters(Masonry& masonry, const Quarry& quarry,
                const castle::Castle& castle, const castle::Wing& wing) {
  const bool east = wing.roof() == castle::Wing::GABLE_EAST;
  const float eaves = EavesOf(castle, wing);
  const float x0 = castle.x() + wing.in().x0() + wing.wall();
  const float z0 = castle.z() + wing.in().z0() + wing.wall();
  const float x1 = castle.x() + wing.in().x1() - wing.wall();
  const float z1 = castle.z() + wing.in().z1() - wing.wall();
  const float half = (east ? z1 - z0 : x1 - x0) / 2.0f;
  const float outer = half + wing.wall();
  const float length = east ? x1 - x0 : z1 - z0;
  const float ridge = eaves + wing.rise() - 0.35f;
  const float wall_y = ridge - wing.rise() * half / outer;
  const Vector3 along = east ? Vector3{1, 0, 0} : Vector3{0, 0, 1};
  const Vector3 across = east ? Vector3{0, 0, 1} : Vector3{1, 0, 0};
  const Vector3 middle = east ? Vector3{x0, 0, (z0 + z1) / 2.0f}
                              : Vector3{(x0 + x1) / 2.0f, 0, z0};
  const auto at = [&](float u, float out, float y) {
    return Vector3{middle.x + along.x * u + across.x * out, y,
                   middle.z + along.z * u + across.z * out};
  };
  Skin boards = quarry.wood;
  boards.tint = Tinted(boards.tint, 0.72f);
  const int bays = std::max(2, static_cast<int>(length / 5.0f));
  constexpr int kRows = 4;
  for (const float side : {-1.0f, 1.0f}) {
    for (int i = 0; i < 2 * bays; ++i) {
      for (int j = 0; j < kRows; ++j) {
        const auto place = [&](int di, int dj) {
          const float up = static_cast<float>(j + dj) / kRows;
          return at(length * static_cast<float>(i + di) /
                        static_cast<float>(2 * bays),
                    side * half * (1.0f - up), std::lerp(wall_y, ridge, up));
        };
        masonry.AddFlat(place(0, 0), place(1, 0), place(1, 1), place(0, 1),
                        Vector3Add(Vector3Scale(across, -side), {0, -1, 0}),
                        boards);
      }
    }
  }
  for (const float side : {-1.0f, 1.0f}) {
    // Boarded up from the wall's top to the roof.
    masonry.AddFlat(at(0.0f, side * half, eaves - 0.05f),
                    at(length, side * half, eaves - 0.05f),
                    at(length, side * half, wall_y + 0.05f),
                    at(0.0f, side * half, wall_y + 0.05f),
                    Vector3Scale(across, -side), quarry.wood);
  }
  const float rise = ridge - wall_y;
  const bool great = wing.hall() > 0.0f && half > 6.0f;
  for (int k = 0; k <= bays; ++k) {
    const float u =
        std::clamp(length * static_cast<float>(k) / static_cast<float>(bays),
                   0.2f, length - 0.2f);
    for (const float side : {-1.0f, 1.0f}) {
      AddBeam(masonry, at(u, side * half, wall_y - 0.15f),
              at(u, 0.0f, ridge - 0.15f), 0.16f, 0.2f, quarry.wood);
      if (great) {
        // A bracket on the wall, a beam out over the hall, a post on its end
        // and braces that arch up to the collar.
        const float out = 0.52f * half;
        const float beam = wall_y - 0.1f;
        AddBeam(masonry, at(u, side * half, beam), at(u, side * out, beam),
                0.2f, 0.24f, quarry.wood);
        AddBeam(masonry, at(u, side * out, beam - 0.5f),
                at(u, side * out, wall_y + rise * 0.46f), 0.17f, 0.17f,
                quarry.wood);
        AddLathe(masonry, at(u, side * out, beam - 1.0f),
                 std::vector<Vector2>{
                     {0.0f, 0.0f}, {0.17f, 0.2f}, {0.1f, 0.34f}, {0.26f, 0.5f}},
                 6, false, quarry.wood);
        constexpr int kArc = 5;
        for (int step = 0; step < kArc; ++step) {
          const auto lower = [&](int s) {
            const float turn = PI / 2.0f * static_cast<float>(s) / kArc;
            return at(u, side * (half - (half - out) * std::sin(turn)),
                      beam - 3.0f * std::cos(turn) * 0.9f - 0.1f);
          };
          AddBeam(masonry, lower(step), lower(step + 1), 0.13f, 0.16f,
                  quarry.wood);
          const auto upper = [&](int s) {
            const float turn = PI / 2.0f * static_cast<float>(s) / kArc;
            return at(u, side * out * std::cos(turn),
                      beam + (0.62f * rise) * std::sin(turn));
          };
          AddBeam(masonry, upper(step), upper(step + 1), 0.13f, 0.17f,
                  quarry.wood);
        }
      } else {
        AddBeam(masonry, at(u, side * half, wall_y - 1.4f),
                at(u, side * half * 0.62f, wall_y + rise * 0.36f), 0.11f, 0.13f,
                quarry.wood);
      }
    }
    const float collar = great ? 0.64f : 0.4f;
    AddBeam(masonry,
            at(u, -half * (1.0f - collar), wall_y + rise * collar - 0.15f),
            at(u, half * (1.0f - collar), wall_y + rise * collar - 0.15f),
            0.15f, 0.2f, quarry.wood);
  }
  for (const float up : {0.3f, 0.62f, 0.96f}) {
    for (const float side : {-1.0f, 1.0f}) {
      AddBeam(masonry,
              at(0.0f, side * half * (1.0f - up), wall_y + rise * up - 0.12f),
              at(length, side * half * (1.0f - up), wall_y + rise * up - 0.12f),
              0.1f, 0.12f, quarry.wood);
    }
  }
}

void AddBattlements(Works& works, const Quarry& quarry,
                    const CastleWall& wall) {
  const float length = wall.length();
  const float half = wall.thickness / 2.0f;
  const float walk = wall.low;
  constexpr float kBase = 0.9f;
  constexpr float kMerlon = 1.95f;
  const Vector3 along{(wall.to.x - wall.from.x) / length, 0.0f,
                      (wall.to.z - wall.from.z) / length};
  const float yaw = std::atan2(-along.z, along.x);
  const auto box = [&](float from, float to, float low, float high, float grow,
                       const Skin& skin) {
    const float u = (from + to) / 2.0f;
    AddBox(works.main,
           {wall.from.x + along.x * u, (low + high) / 2.0f,
            wall.from.z + along.z * u},
           {(to - from) / 2.0f + grow, (high - low) / 2.0f, half + grow}, yaw,
           skin);
  };
  box(0.0f, length, walk - 0.2f, walk + kBase, 0.0f, quarry.stone);
  box(0.0f, length, walk + kBase, walk + kBase + 0.1f, 0.05f, quarry.trim);
  constexpr float kApart = 2.1f;
  const int count = std::max(1, static_cast<int>(std::round(length / kApart)));
  for (int k = 0; k < count; ++k) {
    const float middle =
        length * (static_cast<float>(k) + 0.5f) / static_cast<float>(count);
    const float wide = 0.32f * length / static_cast<float>(count);
    const float top =
        walk + kMerlon + 0.08f * (Dice(77, k, static_cast<int>(length)) - 0.5f);
    box(middle - wide, middle + wide, walk + kBase, top, 0.0f, quarry.stone);
    box(middle - wide, middle + wide, top, top + 0.14f, 0.07f, quarry.trim);
  }
}

void AddRampart(Works& works, const Quarry& quarry, const CastleWall& wall) {
  const float length = wall.length();
  for (const bool left : {true, false}) {
    const WallFrame frame = FaceOf(wall, left);
    std::vector<Gap> gaps;
    gaps.reserve(wall.openings.size());
    for (const CastleOpening& opening : wall.openings) {
      gaps.push_back(GapOf(opening));
    }
    Skin skin = quarry.stone;
    skin.shift = {wall.from.x * 3.1f + (left ? 40.0f : 0.0f), 0.0f};
    AddFace(works.main, frame,
            {.u0 = 0.0f,
             .u1 = length,
             .v0 = wall.low,
             .v1 = wall.high,
             .gaps = gaps,
             .step_u = 6.0f},
            skin);
    const float ground = wall.low + 2.0f * kUnderground;
    Course(works.main, frame, 0.0f, length, ground, gaps, kPlinthProfile,
           quarry.stone);
    Course(works.main, frame, 0.0f, length, wall.high - 0.35f, gaps, kCornice,
           quarry.trim);
    Corbels(works.fine, frame, 0.3f, length - 0.3f, wall.high - 0.85f, 0.8f,
            quarry.trim);
    // Blind arches along it, which keep a long wall from being a blank one.
    const int bays = static_cast<int>(length / 4.6f);
    for (int k = 0; k < bays; ++k) {
      const float u =
          length * (static_cast<float>(k) + 0.5f) / static_cast<float>(bays);
      const Gap arch{.middle = u,
                     .half = 1.65f,
                     .sill = ground + 1.3f,
                     .spring = ground + 2.6f,
                     .top = ground + 4.3f};
      const bool cut = std::ranges::any_of(gaps, [&](const Gap& gap) {
        return std::abs(gap.middle - u) < gap.half + 2.4f;
      });
      if (!cut) {
        AddMould(
            works.main, frame, arch.Outline(), false,
            std::vector<Vector2>{
                {-0.3f, 0.0f}, {-0.24f, 0.18f}, {0.24f, 0.18f}, {0.3f, 0.0f}},
            quarry.trim);
      }
    }
    for (const CastleOpening& opening : wall.openings) {
      DressArch(works, quarry, frame, GapOf(opening));
    }
  }
}

void AddCloister(Works& works, const Quarry& quarry,
                 const castle::Castle& castle,
                 const castle::Cloister& cloister) {
  const float ground = castle.crag().height();
  const float x0 = castle.x() + cloister.in().x0();
  const float z0 = castle.z() + cloister.in().z0();
  const float x1 = castle.x() + cloister.in().x1();
  const float z1 = castle.z() + cloister.in().z1();
  const Place out = WayOf(cloister.open());
  const bool along_x = out.x == 0.0f;
  const float length = along_x ? x1 - x0 : z1 - z0;
  const float deep = along_x ? z1 - z0 : x1 - x0;
  const Vector3 along = along_x ? Vector3{1, 0, 0} : Vector3{0, 0, 1};
  const Vector3 ahead{out.x, 0.0f, out.z};
  const Vector3 corner{along_x || out.x < 0.0f ? x0 : x1, 0.0f,
                       !along_x || out.z < 0.0f ? z0 : z1};
  const WallFrame front = WallFrame::Flat(corner, along, ahead);
  constexpr float kThick = 0.7f;
  const WallFrame back =
      WallFrame::Flat(Vector3Subtract(corner, Vector3Scale(ahead, kThick)),
                      along, Vector3Negate(ahead));
  const int bays =
      std::max(1, static_cast<int>(std::round(length / cloister.every())));
  const float bay = length / static_cast<float>(bays);
  const float top = ground + cloister.height();
  std::vector<Gap> gaps;
  gaps.reserve(bays);
  for (int k = 0; k < bays; ++k) {
    gaps.push_back({.middle = bay * (static_cast<float>(k) + 0.5f),
                    .half = bay / 2.0f - 0.36f,
                    .sill = ground - 0.5f,
                    .spring = ground + 2.1f,
                    .top = top - 0.35f});
  }
  FaceShape shape{.u0 = 0.0f,
                  .u1 = length,
                  .v0 = ground - 0.5f,
                  .v1 = top + 0.55f,
                  .gaps = gaps,
                  .step_u = 40.0f};
  AddFace(works.main, front, shape, quarry.stone);
  AddFace(works.main, back, shape, quarry.stone);
  for (std::size_t k = 0; k < gaps.size(); ++k) {
    const Gap& gap = gaps[k];
    AddReveal(works.main, front, gap, gap, 0.0f, -kThick, quarry.trim);
    std::vector<Vector2> head = gap.Outline();
    head.front().y = gap.spring - 0.1f;
    head.back().y = gap.spring - 0.1f;
    AddMould(works.main, front, head, false,
             std::vector<Vector2>{
                 {-0.02f, 0.0f}, {0.0f, 0.12f}, {0.16f, 0.12f}, {0.22f, 0.0f}},
             quarry.trim);
    // A slim shaft either side carries it.
    for (const float side : {-1.0f, 1.0f}) {
      const Vector3 foot =
          front.At(gap.middle + side * (gap.half + 0.02f), ground, 0.02f);
      AddLathe(works.fine, foot,
               std::vector<Vector2>{{0.2f, 0.0f},
                                    {0.2f, 0.16f},
                                    {0.12f, 0.3f},
                                    {0.11f, 1.78f},
                                    {0.2f, 2.02f},
                                    {0.22f, 2.12f},
                                    {0.0f, 2.14f}},
               8, true, quarry.trim);
    }
  }
  AddMould(works.main, front,
           std::vector<Vector2>{{0.0f, top + 0.55f}, {length, top + 0.55f}},
           false, kCornice, quarry.trim);
  const float low = top + 0.45f;
  AddSlope(works.main,
           {front.At(0.0f, low, 0.4f), along, length,
            Vector3Add(Vector3Scale(ahead, -(deep + 0.4f)),
                       {0.0f, cloister.rise(), 0.0f})},
           quarry.slate,
           static_cast<uint32_t>(static_cast<int32_t>(x0 * 7.0f + z0)));
  // The vault's boards, and a beam at each pillar.
  Skin boards = quarry.wood;
  boards.tint = Tinted(boards.tint, 0.8f);
  works.main.AddFlat(front.At(0.0f, top, -kThick),
                     front.At(length, top, -kThick),
                     front.At(length, top + 0.8f, -deep),
                     front.At(0.0f, top + 0.8f, -deep), {0, -1, 0}, boards);
  for (int k = 0; k <= bays; ++k) {
    const float u =
        std::clamp(bay * static_cast<float>(k), 0.15f, length - 0.15f);
    AddBeam(works.main, front.At(u, top - 0.1f, -kThick),
            front.At(u, top + 0.65f, -deep), 0.12f, 0.14f, quarry.wood);
  }
}

void AddBridge(Works& works, const Quarry& quarry, const castle::Castle& castle,
               std::vector<Lamp>& lamps) {
  const castle::Bridge& bridge = castle.bridge();
  const float ground = castle.crag().height();
  const float x = castle.x() + bridge.x();
  const float z0 = castle.z() + bridge.z0();
  const float length = bridge.z1() - bridge.z0();
  const float half = bridge.width() / 2.0f;
  const float level = bridge.level();
  const float bed = castle.crag().bed() - 1.0f;
  const auto deck = [&](float u) {
    return ground +
           bridge.height() * std::max(u - level, 0.0f) / (length - level);
  };
  const int arches = std::max(bridge.arches(), 1);
  const float bay = BayOf(bridge);
  std::vector<Gap> gaps;
  for (int k = 0; k < arches; ++k) {
    const float middle = kAbutment + bay * (static_cast<float>(k) + 0.5f);
    const float top = deck(middle) - 1.5f;
    gaps.push_back({.middle = middle,
                    .half = bay / 2.0f - kPier,
                    .sill = bed - 1.0f,
                    .spring = top - 0.62f * bay,
                    .top = top});
  }
  const auto frame_at = [&](float side) {
    return WallFrame::Flat({x + side * half, 0.0f, z0}, {0, 0, 1},
                           {side, 0.0f, 0.0f});
  };
  for (const float side : {-1.0f, 1.0f}) {
    const WallFrame frame = frame_at(side);
    Skin skin = quarry.stone;
    skin.shift = {side * 31.0f, 0.0f};
    AddFace(works.main, frame,
            {.u0 = -4.0f,
             .u1 = length + 1.0f,
             .v0 = bed,
             .v1 = ground,
             .gaps = gaps,
             .crest = {{-4.0f, ground + 0.5f},
                       {level, ground + 0.5f},
                       {length, deck(length) + 0.5f},
                       {length + 1.0f, deck(length) + 0.5f}},
             .step_u = 4.0f,
             .step_v = 6.0f},
            skin);
    for (const Gap& gap : gaps) {
      std::vector<Vector2> head = gap.Outline();
      head.front().y = gap.spring - 1.0f;
      head.back().y = gap.spring - 1.0f;
      AddMould(works.main, frame, head, false,
               std::vector<Vector2>{
                   {-0.02f, 0.0f}, {0.0f, 0.12f}, {0.5f, 0.12f}, {0.56f, 0.0f}},
               quarry.trim);
    }
    AddMould(works.main, frame,
             std::vector<Vector2>{{0.0f, ground - 0.35f},
                                  {level, ground - 0.35f},
                                  {length + 0.6f, deck(length) - 0.35f}},
             false, kString, quarry.trim);
    // Cutwaters against the lake, up to refuges in the parapet.
    for (int k = 0; k <= arches; ++k) {
      const float u = kAbutment + bay * static_cast<float>(k);
      const float top = deck(u) + 0.2f;
      const Vector3 middle = frame.At(u, 0.0f, 0.0f);
      const float from = side > 0.0f ? -0.25f : 0.25f;
      AddLathe(works.main, {middle.x, bed, middle.z},
               std::vector<Vector2>{{1.7f, 0.0f},
                                    {1.5f, top - bed - 2.6f},
                                    {1.15f, top - bed - 1.2f},
                                    {1.35f, top - bed - 0.5f},
                                    {1.35f, top - bed + 0.9f},
                                    {0.0f, top - bed + 0.95f}},
               4, false, quarry.stone, from, 0.5f);
      const Vector3 post = frame.At(u, deck(u) + 0.98f, 0.2f);
      AddLathe(works.main, post,
               std::vector<Vector2>{{0.3f, 0.0f},
                                    {0.22f, 0.3f},
                                    {0.13f, 0.5f},
                                    {0.1f, 1.9f},
                                    {0.2f, 2.0f},
                                    {0.0f, 2.06f}},
               8, true, quarry.iron);
      const Vector3 light{post.x, post.y + 2.32f, post.z};
      const int glazed = works.main.corners();
      AddLathe(works.main, {light.x, light.y - 0.28f, light.z},
               std::vector<Vector2>{
                   {0.12f, 0.0f}, {0.2f, 0.1f}, {0.24f, 0.5f}, {0.05f, 0.52f}},
               6, false,
               {.stuff = Stuff::kGlass, .tint = {255, 190, 110, 255}});
      works.main.Shine(glazed, 1.6f);
      AddLathe(
          works.main, {light.x, light.y + 0.22f, light.z},
          std::vector<Vector2>{{0.32f, 0.0f}, {0.1f, 0.22f}, {0.0f, 0.42f}}, 6,
          false, quarry.iron);
      lamps.push_back({.at = light, .reach = 9.0f, .power = 1.0f});
    }
    // The parapet.
    for (const auto& [from, to] :
         {std::pair{0.0f, level}, std::pair{level, length + 1.0f}}) {
      const auto along = [&](float out, float up) {
        return std::pair{frame.At(from, deck(from) + up, out),
                         frame.At(to, deck(to) + up, out)};
      };
      const auto [a, b] = along(0.05f, 1.0f);
      const auto [c, d] = along(-0.45f, 1.0f);
      const auto [e, f] = along(-0.45f, -0.1f);
      const auto [g, h] = along(0.05f, 0.4f);
      works.main.AddFlat(a, b, d, c, {0, 1, 0}, quarry.trim);
      works.main.AddFlat(c, d, f, e, {-side, 0, 0}, quarry.stone);
      works.main.AddFlat(a, b, h, g, {side, 0, 0}, quarry.stone);
    }
  }
  for (const Gap& gap : gaps) {
    AddReveal(works.main, frame_at(1.0f), gap, gap, 0.0f, -2.0f * half,
              quarry.stone);
  }
  constexpr int kLengths = 24;
  const auto stop = [&](int k) {
    return k == 0 ? 0.0f
                  : level + (length - level) * static_cast<float>(k - 1) /
                                static_cast<float>(kLengths - 1);
  };
  for (int k = 0; k < kLengths; ++k) {
    const float a = stop(k);
    const float b = stop(k + 1);
    constexpr int kAcross = 4;
    for (int i = 0; i < kAcross; ++i) {
      const auto corner = [&](float u, int j) {
        const float across = static_cast<float>(j) / kAcross - 0.5f;
        const float px = x + across * bridge.width();
        Skin worn = quarry.flags;
        // Trodden down the middle.
        const float shade = 0.86f + 0.3f * (1.0f - 2.0f * std::abs(across));
        return Masonry::Corner{{px, deck(u) + 0.03f, z0 + u},
                               {0, 1, 0},
                               {u, px},
                               Tinted(worn.tint, shade)};
      };
      works.main.Add(corner(a, i), corner(b, i), corner(b, i + 1),
                     corner(a, i + 1), quarry.flags.stuff);
    }
  }
}

void AddButtress(Works& works, const Quarry& quarry,
                 const CastleButtress& buttress) {
  const Place way = WayOf(buttress.side);
  const Vector3 out{way.x, 0.0f, way.z};
  const Vector3 along{-way.z, 0.0f, way.x};
  const float yaw = std::atan2(out.x, out.z);
  const float half = buttress.width / 2.0f;
  const auto stage = [&](float from, float to, float low, float high,
                         float wide, const Skin& skin) {
    if (skin.stuff == Stuff::kAshlar) {
      // Dressed stones up its front corners.
      constexpr float kEdge = 0.15f;
      for (const float side : {-1.0f, 1.0f}) {
        AddBox(works.main,
               {buttress.x + out.x * (to - kEdge + 0.03f) +
                    along.x * side * (wide - kEdge + 0.03f),
                (low + high) / 2.0f,
                buttress.z + out.z * (to - kEdge + 0.03f) +
                    along.z * side * (wide - kEdge + 0.03f)},
               {kEdge, (high - low) / 2.0f, kEdge}, yaw, quarry.trim);
      }
    }
    const float middle = (from + to) / 2.0f;
    AddBox(works.main,
           {buttress.x + out.x * middle, (low + high) / 2.0f,
            buttress.z + out.z * middle},
           {wide, (high - low) / 2.0f, (to - from) / 2.0f}, yaw, skin);
  };
  // A sloping top, from the wall down to its front.
  const auto weathering = [&](float from, float to, float low, float high,
                              float wide) {
    const auto at = [&](float o, float y, float u) {
      return Vector3{buttress.x + out.x * o + along.x * u, y,
                     buttress.z + out.z * o + along.z * u};
    };
    works.main.AddFlat(at(from, high, -wide), at(from, high, wide),
                       at(to, low, wide), at(to, low, -wide),
                       Vector3Add(out, {0, 1, 0}), quarry.trim);
    for (const float side : {-1.0f, 1.0f}) {
      works.main.AddFlat(at(from, low, side * wide),
                         at(from, high, side * wide), at(to, low, side * wide),
                         Vector3Scale(along, side), quarry.stone);
    }
  };
  const float foot = buttress.low;
  const float tall = buttress.high - foot;
  if (buttress.flying <= 0.0f) {
    const float deep = buttress.depth;
    stage(0.0f, deep, foot, foot + 0.5f * tall, half, quarry.stone);
    weathering(0.65f * deep, deep + 0.06f, foot + 0.5f * tall,
               foot + 0.5f * tall + 0.8f, half + 0.03f);
    stage(0.0f, 0.65f * deep, foot + 0.5f * tall, foot + 0.86f * tall, half,
          quarry.stone);
    weathering(0.0f, 0.65f * deep + 0.06f, foot + 0.86f * tall,
               foot + 0.86f * tall + 1.4f, half + 0.03f);
    return;
  }
  const float pier = buttress.flying;
  constexpr float kPier = 0.75f;
  const float head = buttress.high - 3.4f;
  stage(pier - kPier - 0.2f, pier + kPier + 0.35f, foot, foot + 4.6f,
        half + 0.15f, quarry.stone);
  weathering(pier - kPier, pier + kPier + 0.4f, foot + 4.6f, foot + 5.6f,
             half + 0.17f);
  stage(pier - kPier, pier + kPier, foot + 4.6f, head, half, quarry.stone);
  stage(pier - kPier - 0.08f, pier + kPier + 0.08f, head - 0.2f, head + 0.12f,
        half + 0.08f, quarry.trim);
  // A pinnacle on the pier, whose weight holds it against the arch.
  const Vector3 top{buttress.x + out.x * pier, head + 0.12f,
                    buttress.z + out.z * pier};
  AddBox(works.main, {top.x, top.y + 0.6f, top.z}, {0.42f, 0.6f, 0.42f}, yaw,
         quarry.trim);
  AddLathe(works.main, {top.x, top.y + 1.2f, top.z},
           std::vector<Vector2>{{0.66f, 0.0f},
                                {0.5f, 0.12f},
                                {0.1f, 2.7f},
                                {0.2f, 2.85f},
                                {0.2f, 3.0f},
                                {0.0f, 3.4f}},
           4, false, quarry.trim, 0.125f + yaw / (2.0f * PI));
  for (int k = 0; k < 4; ++k) {
    const float turn = PI / 2.0f * static_cast<float>(k) + yaw;
    AddLathe(works.fine,
             {top.x + 0.42f * std::cos(turn), top.y + 1.15f,
              top.z + 0.42f * std::sin(turn)},
             std::vector<Vector2>{{0.16f, 0.0f}, {0.0f, 0.75f}}, 4, false,
             quarry.trim);
  }
  // The arch goes up from the pier to under the eaves.
  constexpr int kSteps = 9;
  const float low = head - 2.6f;
  const float high = buttress.high - 1.2f;
  const float thick = 0.36f;
  const auto at = [&](float o, float y, float u) {
    return Vector3{buttress.x + out.x * o + along.x * u, y,
                   buttress.z + out.z * o + along.z * u};
  };
  const float span = pier - kPier;
  const auto under = [&](float o) {
    // A quarter of an ellipse, flat where it meets the wall.
    const float share = 1.0f - o / span;
    return low + (high - 0.9f - low) *
                     std::sqrt(std::max(1.0f - (1.0f - share) * (1.0f - share),
                                        0.0f));
  };
  const auto over = [&](float o) {
    return std::lerp(high + 0.7f, head - 0.3f, o / span);
  };
  for (int k = 0; k < kSteps; ++k) {
    const float a = span * static_cast<float>(k) / kSteps;
    const float b = span * static_cast<float>(k + 1) / kSteps;
    for (const float side : {-1.0f, 1.0f}) {
      works.main.AddFlat(
          at(a, under(a), side * thick), at(b, under(b), side * thick),
          at(b, over(b), side * thick), at(a, over(a), side * thick),
          Vector3Scale(along, side), quarry.trim);
    }
    works.main.AddFlat(at(a, under(a), -thick), at(a, under(a), thick),
                       at(b, under(b), thick), at(b, under(b), -thick),
                       {0, -1, 0}, quarry.trim);
  }
  AddBeam(works.main, at(0.0f, over(0.0f), 0.0f), at(span, over(span), 0.0f),
          thick + 0.1f, 0.12f, quarry.trim);
}

void AddRail(Masonry& masonry, const Quarry& quarry, const CastleWall& wall) {
  const float length = wall.length();
  const Vector3 from{wall.from.x, wall.low, wall.from.z};
  const Vector3 to{wall.to.x, wall.low, wall.to.z};
  const auto up = [](Vector3 at, float y) {
    return Vector3{at.x, at.y + y, at.z};
  };
  AddBeam(masonry, up(from, 1.0f), up(to, 1.0f), 0.11f, 0.06f, quarry.trim);
  AddBeam(masonry, up(from, 0.08f), up(to, 0.08f), 0.1f, 0.08f, quarry.trim);
  const int count = std::max(2, static_cast<int>(length / 0.42f));
  for (int k = 0; k <= count; ++k) {
    const Vector3 at = Vector3Lerp(
        from, to, static_cast<float>(k) / static_cast<float>(count));
    const bool post = k % 8 == 0 || k == count;
    if (post) {
      AddBox(masonry, up(at, 0.58f), {0.13f, 0.58f, 0.13f}, 0.0f, quarry.trim);
      AddLathe(
          masonry, up(at, 1.16f),
          std::vector<Vector2>{{0.1f, 0.0f}, {0.15f, 0.12f}, {0.0f, 0.28f}}, 6,
          true, quarry.trim);
      continue;
    }
    AddLathe(masonry, up(at, 0.15f),
             std::vector<Vector2>{
                 {0.05f, 0.0f}, {0.09f, 0.25f}, {0.045f, 0.6f}, {0.07f, 0.8f}},
             5, true, quarry.trim);
  }
}

}  // namespace nanommo
