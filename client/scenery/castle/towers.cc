#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/scenery/castle/parts.h"

namespace nanommo {

namespace {

constexpr int kSides = 32;

// All round a tower's face at a height, but for its doorways.
void Band(Masonry& masonry, const CastleRing& ring, float radius, float v,
          std::span<const Vector2> profile, const Skin& skin) {
  std::vector<Vector2> turned;
  turned.reserve(profile.size());
  for (const Vector2& point : profile) {
    turned.push_back({radius + point.y, v + point.x});
  }
  const auto cut = [&](int side) {
    const float middle = (static_cast<float>(side) + 0.5f) / kSides;
    return std::ranges::any_of(
        ring.openings, [&](const CastleOpening& opening) {
          const float apart = middle - opening.at;
          return !opening.window() && opening.sill < v + profile.back().x &&
                 opening.top > v + profile.front().x &&
                 std::abs(apart - std::round(apart)) * 2.0f * PI * radius <
                     opening.width / 2.0f + PI * radius / kSides;
        });
  };
  int from = 0;
  for (int side = 0; side <= kSides; ++side) {
    if (side == kSides || cut(side)) {
      if (side > from) {
        AddLathe(masonry, {ring.x, 0.0f, ring.z}, turned, side - from, true,
                 skin, static_cast<float>(from) / kSides,
                 static_cast<float>(side - from) / kSides);
      }
      from = side + 1;
    }
  }
}

constexpr std::array<Vector2, 4> kString = {
    {{-0.16f, 0.0f}, {-0.04f, 0.15f}, {0.12f, 0.15f}, {0.24f, 0.0f}}};

struct Cone {
  Vector3 middle;
  float radius;
  float eaves;
  float tall;
};

// A witch's hat, wide and flat at the eaves and steep over them.
float RadiusAt(const Cone& cone, float up) {
  const float share = up / cone.tall;
  const float flare = std::pow(std::max(1.0f - share * 7.0f, 0.0f), 2.0f);
  return cone.radius * (0.86f * (1.0f - share) + 0.14f * flare);
}

void AddCone(Works& works, const Quarry& quarry, const Cone& cone,
             uint32_t seed) {
  // Bands of whole rows of slates, with fewer in a row further up.
  constexpr float kRow = 0.27f;
  constexpr float kSlate = 0.34f;
  const float steep =
      std::sqrt(cone.tall * cone.tall + cone.radius * cone.radius) / cone.tall;
  const int bands = std::max(4, static_cast<int>(cone.tall / 1.6f));
  float run = 0.0f;
  const auto up_at = [&](int band) {
    const float share = static_cast<float>(band) / static_cast<float>(bands);
    // Closer together over the eaves, where it bends.
    return cone.tall * (0.45f * share + 0.55f * share * share) * 0.985f;
  };
  // It has settled a little to one side.
  const float lean = 0.025f * cone.tall;
  const float way = 2.0f * PI * Dice(seed, 1, 1);
  const auto place = [&](float up, float angle) {
    const float radius = RadiusAt(cone, up);
    const float share = up / cone.tall;
    const float off = lean * share * share;
    return Vector3{
        cone.middle.x + radius * std::cos(angle) + off * std::cos(way),
        cone.eaves + up,
        cone.middle.z + radius * std::sin(angle) + off * std::sin(way)};
  };
  for (int band = 0; band < bands; ++band) {
    const float low = up_at(band);
    const float high = up_at(band + 1);
    const float middle = RadiusAt(cone, (low + high) / 2.0f);
    const float slates =
        std::max(6.0f, std::round(2.0f * PI * middle / kSlate));
    const float length =
        std::max(1.0f, std::round((high - low) * steep / kRow)) * kRow;
    const float slope =
        (RadiusAt(cone, low) - RadiusAt(cone, high)) / (high - low);
    for (int k = 0; k < kSides; ++k) {
      const auto corner = [&](int side, float up, float v) {
        const float share = static_cast<float>(side) / kSides;
        const float angle = 2.0f * PI * share;
        const Vector3 out =
            Vector3Normalize({std::cos(angle), slope, std::sin(angle)});
        return Masonry::Corner{place(up, angle),
                               out,
                               {share * slates * kSlate, run + v},
                               quarry.slate.tint};
      };
      works.main.Add(corner(k, low, 0.0f), corner(k + 1, low, 0.0f),
                     corner(k + 1, high, length), corner(k, high, length),
                     quarry.slate.stuff);
    }
    run += length;
  }
  // Under the eaves.
  AddLathe(works.main, {cone.middle.x, cone.eaves, cone.middle.z},
           std::vector<Vector2>{{cone.radius - 1.0f, -0.25f},
                                {cone.radius - 0.05f, -0.16f},
                                {cone.radius, 0.0f}},
           kSides, false, quarry.wood);
  const Vector3 tip = place(up_at(bands), 0.0f);
  const Vector3 axis{cone.middle.x + lean * std::cos(way), tip.y - 0.5f,
                     cone.middle.z + lean * std::sin(way)};
  AddLathe(works.main, axis,
           std::vector<Vector2>{{0.3f, 0.0f},
                                {0.22f, 0.4f},
                                {0.12f, 0.6f},
                                {0.26f, 0.95f},
                                {0.26f, 1.15f},
                                {0.08f, 1.45f},
                                {0.05f, 3.6f},
                                {0.0f, 3.7f}},
           8, true, quarry.gold);
  // A swallow-tailed vane.
  const float turn = way + 1.0f;
  const Vector3 along{std::cos(turn), 0.0f, std::sin(turn)};
  const auto at = [&](float u, float v) {
    return Vector3{axis.x + along.x * u, axis.y + v, axis.z + along.z * u};
  };
  const Vector3 side{-along.z, 0.0f, along.x};
  for (const float face : {-1.0f, 1.0f}) {
    const Vector3 out = Vector3Scale(side, face);
    works.main.AddFlat(at(0.05f, 2.4f), at(0.05f, 3.3f), at(1.1f, 3.15f),
                       at(0.8f, 2.86f), out, quarry.gold);
    works.main.AddFlat(at(0.05f, 2.4f), at(0.8f, 2.86f), at(1.1f, 2.55f), out,
                       quarry.gold);
  }
  // A great one has little windows.
  if (cone.radius < 6.5f) {
    return;
  }
  const int lucarnes = 4;
  for (int k = 0; k < lucarnes; ++k) {
    const float angle =
        2.0f * PI * (static_cast<float>(k) + 0.5f) / lucarnes + way;
    const float up = 0.2f * cone.tall;
    const float radius = RadiusAt(cone, up);
    const Vector3 out{std::cos(angle), 0.0f, std::sin(angle)};
    const Vector3 across{-out.z, 0.0f, out.x};
    const WallFrame frame =
        WallFrame::Flat({cone.middle.x + out.x * (radius + 0.15f), 0.0f,
                         cone.middle.z + out.z * (radius + 0.15f)},
                        across, out);
    const float base = cone.eaves + up;
    const Gap window{.half = 0.42f,
                     .sill = base + 0.4f,
                     .spring = base + 1.2f,
                     .top = base + 1.8f};
    AddFace(works.main, frame,
            {.u0 = -0.8f,
             .u1 = 0.8f,
             .v0 = base - 0.6f,
             .v1 = base + 1.7f,
             .gaps = {window},
             .crest = {{-0.8f, base + 1.7f},
                       {0.0f, base + 3.0f},
                       {0.8f, base + 1.7f}}},
            quarry.plaster);
    const int from = works.main.corners();
    AddPane(works.main, frame, window, -0.1f, quarry.glass);
    works.main.Shine(from, k % 2 == 0 ? 1.0f : 0.2f);
    const auto spot = [&](float u, float v, float in) {
      return frame.At(u, v, -in);
    };
    const auto back = [&](float y) {
      return radius + 0.15f - RadiusAt(cone, y - cone.eaves) * 0.97f;
    };
    for (const float edge : {-1.0f, 1.0f}) {
      works.main.AddFlat(spot(edge * 0.98f, base + 1.55f, -0.2f),
                         spot(0.0f, base + 3.1f, -0.2f),
                         spot(0.0f, base + 3.1f, back(base + 3.1f)),
                         spot(edge * 0.98f, base + 1.55f, back(base + 1.55f)),
                         Vector3Add(Vector3Scale(across, edge), {0, 1, 0}),
                         quarry.slate);
      works.main.AddFlat(spot(edge * 0.8f, base - 0.6f, 0.0f),
                         spot(edge * 0.8f, base + 1.7f, 0.0f),
                         spot(edge * 0.8f, base + 1.7f, back(base + 1.7f)),
                         Vector3Scale(across, edge), quarry.plaster);
    }
    AddLathe(works.main, spot(0.0f, base + 3.05f, -0.1f),
             std::vector<Vector2>{{0.09f, 0.0f}, {0.12f, 0.3f}, {0.0f, 1.0f}},
             5, false, quarry.gold);
  }
}

float EavesOf(const CastleRing& ring) { return ring.high; }

}  // namespace

void AddTower(Works& works, const Quarry& quarry, const castle::Castle& castle,
              const CastlePlan& plan, const CastleRing& ring,
              std::vector<Spout>& spouts) {
  const castle::Tower& tower = castle.towers(ring.tower);
  const Vector3 middle{ring.x, 0.0f, ring.z};
  const int top = tower.lowest() + tower.floors() - 1;
  const float top_floor = FloorOf(castle, top);
  const bool cone = tower.top() == castle::Tower::CONE;
  const float over = tower.overhang();
  const float foot = plan.ground - 2.0f;
  const uint32_t seed = 900 + 50 * static_cast<uint32_t>(ring.tower);
  // The top storey stands out over corbels.
  const float corbels = cone ? top_floor - 0.3f : top_floor - 1.4f;
  const float upper = ring.outer + over;
  const auto openings = [&](bool high) {
    std::vector<const CastleOpening*> in;
    for (const CastleOpening& opening : ring.openings) {
      if ((opening.sill >= corbels) == high && opening.top > foot) {
        in.push_back(&opening);
      }
    }
    return in;
  };
  const auto shell = [&](float radius, float v0, float v1, bool high) {
    const WallFrame frame = WallFrame::Round(middle, radius);
    FaceShape shape{.u0 = 0.0f,
                    .u1 = 2.0f * PI * radius,
                    .v0 = v0,
                    .v1 = v1,
                    .step_u = 2.0f * PI * radius / kSides,
                    .step_v = 6.0f};
    for (const CastleOpening* opening : openings(high)) {
      const Gap gap = GapOf(*opening, radius);
      shape.gaps.push_back(gap);
      // Across the seam.
      for (const float round : {-1.0f, 1.0f}) {
        Gap other = gap;
        other.middle += round * shape.u1;
        if (other.middle + other.half > 0.0f &&
            other.middle - other.half < shape.u1) {
          shape.gaps.push_back(other);
        }
      }
      if (opening->window()) {
        DressWindow(works, quarry, frame, *opening, gap,
                    seed + static_cast<uint32_t>(shape.gaps.size()));
      } else {
        DressArch(works, quarry, frame, gap);
      }
    }
    Skin skin = quarry.stone;
    skin.shift = {17.3f * static_cast<float>(ring.tower), 0.0f};
    AddFace(works.main, frame, shape, skin);
  };
  shell(ring.outer, foot, cone ? corbels : EavesOf(ring), false);
  // A battered foot.
  Band(works.main, ring, ring.outer, plan.ground,
       std::vector<Vector2>{{-2.0f, 0.45f}, {0.4f, 0.4f}, {1.8f, 0.0f}},
       quarry.stone);
  for (int storey = 1; storey < top; storey += 2) {
    Band(works.main, ring, ring.outer, FloorOf(castle, storey) - 0.1f, kString,
         quarry.trim);
  }
  if (cone) {
    shell(upper, corbels + 1.0f, EavesOf(ring), true);
    Band(works.main, ring, ring.outer, corbels,
         std::vector<Vector2>{{-0.7f, 0.0f},
                              {-0.3f, 0.12f},
                              {0.1f, 0.3f * over + 0.1f},
                              {0.7f, over},
                              {0.86f, over + 0.14f},
                              {1.06f, over + 0.14f},
                              {1.14f, over}},
         quarry.trim);
    Band(works.main, ring, upper, EavesOf(ring) - 0.45f,
         std::vector<Vector2>{
             {-0.4f, 0.0f}, {-0.1f, 0.22f}, {0.4f, 0.3f}, {0.42f, 0.0f}},
         quarry.trim);
  }
  const int brackets =
      std::max(8, static_cast<int>(2.0f * PI * ring.outer / 1.25f));
  const float bracket_top = cone ? corbels + 0.75f : top_floor - 0.15f;
  for (int k = 0; k < brackets; ++k) {
    const float angle =
        2.0f * PI * static_cast<float>(k) / static_cast<float>(brackets);
    const Vector3 out{std::cos(angle), 0.0f, std::sin(angle)};
    const auto at = [&](float from, float v) {
      return Vector3{middle.x + out.x * from, v, middle.z + out.z * from};
    };
    AddBeam(works.fine, at(ring.outer - 0.1f, bracket_top - 1.15f),
            at(ring.outer + over * 0.7f + 0.1f, bracket_top - 0.35f), 0.15f,
            0.2f, quarry.trim);
    AddBeam(works.fine, at(ring.outer - 0.1f, bracket_top - 0.18f),
            at(ring.outer + over + 0.1f, bracket_top - 0.18f), 0.15f, 0.17f,
            quarry.trim);
  }
  // On the corbels, looking out over the land.
  const int gargoyles = ring.outer > 6.0f ? 8 : ring.outer > 5.2f ? 6 : 4;
  for (int k = 0; k < gargoyles; ++k) {
    const float share =
        (static_cast<float>(k) + 0.5f) / static_cast<float>(gargoyles);
    const float angle = 2.0f * PI * share;
    // Out far enough under a roof for its head to clear the eaves.
    const float from = upper + (cone ? 0.4f : 0.1f);
    const Vector3 at{middle.x + from * std::cos(angle),
                     cone ? EavesOf(ring) - 1.45f : top_floor - 0.3f,
                     middle.z + from * std::sin(angle)};
    spouts.push_back(AddGargoyle(works.fine, quarry, at, PI / 2.0f - angle,
                                 0.85f + 0.05f * ring.outer / 5.0f, cone,
                                 seed + static_cast<uint32_t>(k)));
  }
  if (cone) {
    AddCone(works, quarry,
            {.middle = middle,
             .radius = upper + 0.75f,
             .eaves = EavesOf(ring) - 0.1f,
             .tall = tower.roof()},
            seed);
    return;
  }
  // Battlements out over the corbels.
  const float walk = top_floor;
  AddLathe(works.main, middle,
           std::vector<Vector2>{{ring.outer, walk - 0.75f},
                                {upper + 0.02f, walk - 0.35f},
                                {upper + 0.12f, walk - 0.2f},
                                {upper + 0.12f, walk},
                                {upper, walk + 0.04f}},
           kSides, true, quarry.trim);
  Skin stone = quarry.stone;
  const float thick = 0.45f + over;
  AddLathe(works.main, middle,
           std::vector<Vector2>{{upper, walk}, {upper, walk + 0.95f}}, kSides,
           true, stone);
  AddLathe(works.main, middle,
           std::vector<Vector2>{{upper + 0.06f, walk + 0.9f},
                                {upper + 0.06f, walk + 1.02f},
                                {upper - thick, walk + 1.02f},
                                {upper - thick, walk - 0.05f}},
           kSides, true, quarry.trim);
  const int merlons = static_cast<int>(2.0f * PI * upper / 2.3f);
  for (int k = 0; k < merlons; ++k) {
    const float from = static_cast<float>(k) / static_cast<float>(merlons);
    const float sweep = 0.62f / static_cast<float>(merlons);
    AddLathe(works.main, middle,
             std::vector<Vector2>{{upper, walk + 1.0f},
                                  {upper, walk + 2.0f},
                                  {upper + 0.08f, walk + 2.02f},
                                  {upper + 0.02f, walk + 2.2f},
                                  {upper - thick, walk + 2.2f},
                                  {upper - thick, walk + 1.0f}},
             3, false, stone, from, sweep);
    for (const float end : {from, from + sweep}) {
      const float angle = 2.0f * PI * end;
      const Vector3 way{std::cos(angle), 0.0f, std::sin(angle)};
      const auto at = [&](float radius, float v) {
        return Vector3{middle.x + way.x * radius, v, middle.z + way.z * radius};
      };
      const float turned = end > from ? 1.0f : -1.0f;
      works.main.AddFlat(at(upper, walk + 1.0f), at(upper, walk + 2.2f),
                         at(upper - thick, walk + 2.2f),
                         at(upper - thick, walk + 1.0f),
                         {-way.z * turned, 0.0f, way.x * turned}, stone);
    }
  }
}

void AddTowerInside(Works& works, const Quarry& quarry,
                    const castle::Castle& castle, const CastleRing& ring,
                    std::vector<Lamp>& lamps) {
  const castle::Tower& tower = castle.towers(ring.tower);
  const Vector3 middle{ring.x, 0.0f, ring.z};
  const int lowest = tower.lowest();
  const int top = lowest + tower.floors() - 1;
  const float base = FloorOf(castle, lowest);
  const bool cone = tower.top() == castle::Tower::CONE;
  const float head = cone ? ring.high : FloorOf(castle, top) - 0.35f;
  const uint32_t seed = 900 + 50 * static_cast<uint32_t>(ring.tower);
  Masonry& main = works.main;
  const WallFrame wall = WallFrame::Round(middle, ring.inner, true);
  FaceShape shape{.u0 = 0.0f,
                  .u1 = 2.0f * PI * ring.inner,
                  .v0 = base,
                  .v1 = head,
                  .step_u = 2.0f * PI * ring.inner / kSides,
                  .step_v = 1.5f};
  for (const CastleOpening& opening : ring.openings) {
    Gap gap = GapOf(opening, ring.inner);
    if (opening.window()) {
      DressInside(main, quarry, wall, opening, gap, ring.outer - ring.inner,
                  seed + static_cast<uint32_t>(shape.gaps.size()));
      gap = gap.Inside(opening.kind == CastleOpening::Kind::kSlit ? -0.35f
                                                                  : -0.3f);
    } else {
      DressArch(works, quarry, wall, gap);
    }
    shape.gaps.push_back(gap);
    for (const float round : {-1.0f, 1.0f}) {
      Gap other = gap;
      other.middle += round * shape.u1;
      if (other.middle + other.half > 0.0f &&
          other.middle - other.half < shape.u1) {
        shape.gaps.push_back(other);
      }
    }
  }
  Skin stone = quarry.stone;
  stone.shift = {5.1f * static_cast<float>(ring.tower) + 3.0f, 0.0f};
  AddFace(main, wall, shape, stone);

  const auto disc = [&](float inner, float outer, float from, float sweep,
                        float height, bool up, const Skin& skin) {
    const int sides = std::max(4, static_cast<int>(std::ceil(kSides * sweep)));
    const int rings = std::max(1, static_cast<int>((outer - inner) / 1.6f));
    for (int k = 0; k < sides; ++k) {
      for (int r = 0; r < rings; ++r) {
        const auto corner = [&](int dk, int dr) {
          const float angle = 2.0f * PI *
                              (from + sweep * static_cast<float>(k + dk) /
                                          static_cast<float>(sides));
          const float radius =
              std::lerp(inner, outer,
                        static_cast<float>(r + dr) / static_cast<float>(rings));
          const Vector3 at{middle.x + radius * std::cos(angle), height,
                           middle.z + radius * std::sin(angle)};
          return Masonry::Corner{
              at, {0.0f, up ? 1.0f : -1.0f, 0.0f}, {at.x, at.z}, skin.tint};
        };
        main.Add(corner(0, 0), corner(1, 0), corner(1, 1), corner(0, 1),
                 skin.stuff);
      }
    }
  };
  constexpr float kThick = 0.4f;
  Skin boards = quarry.wood;
  const float stair = tower.stair();
  const float level = tower.level() / 360.0f;
  float landing = TurnAt(tower.landing()) - level / 2.0f;
  landing -= std::floor(landing);
  const float climbs = landing + level;
  const float rest = 1.0f - level;
  const auto edge = [&](float radius, float from, float sweep, float height,
                        bool outward) {
    const std::vector<Vector2> profile =
        outward
            ? std::vector<Vector2>{{radius, height - kThick}, {radius, height}}
            : std::vector<Vector2>{{radius, height}, {radius, height - kThick}};
    AddLathe(main, middle, profile,
             std::max(4, static_cast<int>(kSides * sweep)), true, quarry.trim,
             from, sweep);
  };
  const auto across = [&](float turn, float height, float side) {
    // The landing's end, over the stair that goes under it.
    const float angle = 2.0f * PI * turn;
    const Vector3 way{std::cos(angle), 0.0f, std::sin(angle)};
    const auto at = [&](float radius, float v) {
      return Vector3{middle.x + way.x * radius, v, middle.z + way.z * radius};
    };
    main.AddFlat(at(stair, height - kThick), at(stair, height),
                 at(ring.inner, height), at(ring.inner, height - kThick),
                 {-way.z * side, 0.0f, way.x * side}, quarry.trim);
  };
  for (int storey = lowest; storey <= top; ++storey) {
    const float height = FloorOf(castle, storey);
    const bool stairs_here =
        stair > 0.0f && storey > tower.from() && storey <= tower.to();
    if (!stairs_here) {
      // With a hole for the stair that comes up through it from a cellar.
      if (stair > 0.0f && storey == 0 && tower.from() < 0) {
        disc(stair, ring.inner, landing, level, height + 0.02f, true,
             quarry.flags);
        disc(0.0f, stair, 0.0f, 1.0f, height + 0.02f, true, quarry.flags);
      } else {
        disc(0.0f, ring.inner, 0.0f, 1.0f, height + 0.02f, true, quarry.flags);
      }
      if (storey > lowest) {
        disc(0.0f, ring.inner, 0.0f, 1.0f, height - kThick, false, boards);
      }
      continue;
    }
    const bool full = tower.rooms() || storey == tower.to();
    disc(stair, ring.inner, landing, level, height + 0.01f, true, quarry.flags);
    disc(stair, ring.inner, landing, level, height - kThick, false,
         quarry.trim);
    across(landing, height, -1.0f);
    across(climbs, height, 1.0f);
    if (full) {
      const Skin& floor = tower.rooms() ? quarry.wood : quarry.flags;
      disc(0.0f, stair, 0.0f, 1.0f, height + 0.01f, true, floor);
      disc(0.0f, stair, 0.0f, 1.0f, height - kThick, false, boards);
      edge(stair, climbs, rest, height, true);
    } else {
      edge(stair, landing, level, height, false);
    }
  }
  // The turns, each a flight of worn steps with a soffit under it.
  if (stair > 0.0f) {
    for (int storey = tower.from() + 1; storey <= tower.to(); ++storey) {
      const float low = FloorOf(castle, storey - 1);
      const float rise = castle.storey();
      const int steps = static_cast<int>(std::round(rise / 0.185f));
      for (int k = 0; k < steps; ++k) {
        const float a =
            climbs + rest * static_cast<float>(k) / static_cast<float>(steps);
        const float b = climbs + rest * static_cast<float>(k + 1) /
                                     static_cast<float>(steps);
        const float under =
            low + rise * static_cast<float>(k) / static_cast<float>(steps);
        const float height = low + rise * (static_cast<float>(k) + 0.5f) /
                                       static_cast<float>(steps);
        const auto at = [&](float turn, float radius, float v) {
          const float angle = 2.0f * PI * turn;
          return Vector3{middle.x + radius * std::cos(angle), v,
                         middle.z + radius * std::sin(angle)};
        };
        // Hollow in the middle, where the feet go.
        const float half = (stair + ring.inner) / 2.0f;
        const float worn = height - 0.025f;
        Skin tread = quarry.trim;
        tread.tint =
            Tinted(quarry.flags.tint, 0.96f + 0.14f * Dice(seed, k, storey));
        Skin riser = quarry.trim;
        riser.tint = Tinted(riser.tint, 0.72f);
        const float before = height - rise / static_cast<float>(steps);
        const Vector3 back =
            Vector3Subtract(at(a, half, 0.0f), at(b, half, 0.0f));
        for (const bool outer : {false, true}) {
          const float r0 = outer ? half : stair;
          const float r1 = outer ? ring.inner : half;
          const float h0 = outer ? worn : height;
          const float h1 = outer ? height : worn;
          const auto corner = [&](float turn, float radius, float v) {
            const Vector3 p = at(turn, radius, v);
            return Masonry::Corner{
                p,
                {0.0f, 1.0f, 0.0f},
                {radius, turn * 2.0f * PI * half},
                Tinted(tread.tint, v < height ? 1.12f : 0.94f)};
          };
          main.Add(corner(a - 0.002f, r0, h0), corner(a - 0.002f, r1, h1),
                   corner(b, r1, h1), corner(b, r0, h0), tread.stuff);
          main.AddFlat(at(a, r0, before - 0.03f), at(a, r1, before - 0.03f),
                       at(a, r1, h1), at(a, r0, h0), back, riser);
        }
        const auto soffit = [&](float turn, float radius, float v) {
          return Masonry::Corner{at(turn, radius, v),
                                 {0.0f, -1.0f, 0.0f},
                                 {radius, turn * 2.0f * PI * half},
                                 Tinted(quarry.trim.tint, 0.7f)};
        };
        const float next = under + rise / static_cast<float>(steps);
        main.Add(soffit(a, stair, under - 0.26f),
                 soffit(a, ring.inner, under - 0.26f),
                 soffit(b, ring.inner, next - 0.26f),
                 soffit(b, stair, next - 0.26f), quarry.trim.stuff);
        if (tower.rooms()) {
          continue;
        }
        // The open side, with its rail.
        const Vector3 in =
            Vector3Subtract({middle.x, 0.0f, middle.z}, at(a, stair, 0.0f));
        main.AddFlat(at(a, stair, under - 0.26f), at(b, stair, next - 0.26f),
                     at(b, stair, height), at(a, stair, height), in,
                     quarry.trim);
        AddBeam(main, at(a, stair + 0.09f, under + 1.05f),
                at(b, stair + 0.09f, next + 1.05f), 0.08f, 0.06f, quarry.trim);
        AddLathe(
            main, at((a + b) / 2.0f, stair + 0.09f, height),
            std::vector<Vector2>{
                {0.05f, 0.0f}, {0.075f, 0.3f}, {0.04f, 0.65f}, {0.055f, 1.03f}},
            5, true, quarry.trim);
      }
      if (tower.rooms() || stair <= 1.2f) {
        continue;
      }
      // Along the landing.
      if (storey < tower.to()) {
        constexpr int kPosts = 9;
        for (int k = 0; k <= kPosts; ++k) {
          const float turn = landing + level * static_cast<float>(k) / kPosts;
          const float next =
              landing + level * static_cast<float>(k + 1) / kPosts;
          const float height = FloorOf(castle, storey);
          const auto at = [&](float t, float v) {
            const float angle = 2.0f * PI * t;
            return Vector3{middle.x + (stair + 0.09f) * std::cos(angle), v,
                           middle.z + (stair + 0.09f) * std::sin(angle)};
          };
          AddLathe(main, at(turn, height),
                   std::vector<Vector2>{{0.05f, 0.0f},
                                        {0.075f, 0.3f},
                                        {0.04f, 0.65f},
                                        {0.055f, 1.03f}},
                   5, true, quarry.trim);
          if (k < kPosts) {
            AddBeam(main, at(turn, height + 1.05f), at(next, height + 1.05f),
                    0.08f, 0.06f, quarry.trim);
          }
        }
      }
    }
    // The drum round the rooms, or a newel in a narrow tower.
    const float low = FloorOf(castle, tower.from());
    const float high = FloorOf(castle, tower.to());
    if (tower.rooms()) {
      const float inside = stair - 0.35f;
      for (int storey = tower.from(); storey < tower.to(); ++storey) {
        const float foot = FloorOf(castle, storey);
        const float roof = foot + castle.storey() - kThick;
        const auto drum = [&](float radius, bool inward, float v0, float v1) {
          const WallFrame frame = WallFrame::Round(middle, radius, inward);
          FaceShape round{.u0 = climbs * 2.0f * PI * radius,
                          .u1 = (climbs + rest) * 2.0f * PI * radius,
                          .v0 = v0,
                          .v1 = v1,
                          .step_u = 2.0f * PI * radius / kSides,
                          .step_v = 1.5f};
          AddFace(main, frame, round, stone);
          // Over the way in from the landing.
          round.u0 = landing * 2.0f * PI * radius;
          round.u1 = climbs * 2.0f * PI * radius;
          round.v0 = foot + 3.1f;
          AddFace(main, frame, round, stone);
        };
        drum(stair, false, foot, foot + castle.storey());
        drum(inside, true, foot, roof);
        for (const float turn : {landing, climbs}) {
          const float angle = 2.0f * PI * turn;
          const Vector3 way{std::cos(angle), 0.0f, std::sin(angle)};
          const auto at = [&](float radius, float v) {
            return Vector3{middle.x + way.x * radius, v,
                           middle.z + way.z * radius};
          };
          const float side = turn == landing ? 1.0f : -1.0f;
          main.AddFlat(at(inside, foot), at(stair, foot),
                       at(stair, foot + 3.1f), at(inside, foot + 3.1f),
                       {-way.z * side, 0.0f, way.x * side}, quarry.trim);
        }
        AddLathe(
            main, middle,
            std::vector<Vector2>{{stair, foot + 3.1f}, {inside, foot + 3.1f}},
            8, true, quarry.trim, landing, level);
      }
    } else if (stair <= 1.2f) {
      AddLathe(main, middle, std::vector<Vector2>{{stair, low}, {stair, high}},
               12, true, stone);
    }
    // Round the last turn on the top floor.
    const float top_floor = high;
    const int posts =
        std::max(6, static_cast<int>(2.0f * PI * stair * rest / 0.4f));
    for (int k = 0; k <= posts; ++k) {
      const auto at = [&](int step, float v) {
        const float angle = 2.0f * PI *
                            (climbs + rest * static_cast<float>(step) /
                                          static_cast<float>(posts));
        return Vector3{middle.x + (stair - 0.1f) * std::cos(angle), v,
                       middle.z + (stair - 0.1f) * std::sin(angle)};
      };
      AddLathe(
          main, at(k, top_floor),
          std::vector<Vector2>{
              {0.05f, 0.0f}, {0.075f, 0.3f}, {0.04f, 0.65f}, {0.055f, 1.03f}},
          5, true, quarry.trim);
      if (k < posts) {
        AddBeam(main, at(k, top_floor + 1.05f), at(k + 1, top_floor + 1.05f),
                0.09f, 0.06f, quarry.trim);
      }
    }
  }
  if (cone) {
    Skin rafters = quarry.wood;
    rafters.tint = Tinted(rafters.tint, 0.75f);
    AddLathe(main, middle,
             std::vector<Vector2>{{0.4f, head + 0.72f * tower.roof()},
                                  {ring.inner + 0.05f, head - 0.02f}},
             kSides, true, rafters);
    constexpr int kRafters = 12;
    for (int k = 0; k < kRafters; ++k) {
      const float angle = 2.0f * PI * static_cast<float>(k) / kRafters;
      AddBeam(main,
              {middle.x + (ring.inner - 0.1f) * std::cos(angle), head - 0.1f,
               middle.z + (ring.inner - 0.1f) * std::sin(angle)},
              {middle.x, head + 0.7f * tower.roof(), middle.z}, 0.11f, 0.14f,
              quarry.wood);
    }
    for (const float angle : {0.0f, PI / 2.0f}) {
      const Vector3 out{std::cos(angle) * ring.inner, 0.0f,
                        std::sin(angle) * ring.inner};
      AddBeam(main, {middle.x - out.x, head + 0.1f, middle.z - out.z},
              {middle.x + out.x, head + 0.1f, middle.z + out.z}, 0.16f, 0.2f,
              quarry.wood);
    }
  }
  // A torch over each landing, and one half way up each turn.
  for (int storey = std::max(lowest, stair > 0.0f ? tower.from() : lowest);
       storey <= top; ++storey) {
    if (!cone && storey == top) {
      break;
    }
    const float foot = FloorOf(castle, storey);
    const auto torch = [&](float turn, float height) {
      const float at_wall = 2.0f * PI * ring.inner * (turn - std::floor(turn));
      const bool cut = std::ranges::any_of(shape.gaps, [&](const Gap& gap) {
        return std::abs(gap.middle - at_wall) < gap.half + 0.35f &&
               gap.sill < height + 0.6f && gap.top > height - 0.6f;
      });
      if (!cut) {
        AddTorch(works, quarry, wall.At(at_wall, height, 0.0f),
                 wall.Out(at_wall), lamps);
      }
      return !cut;
    };
    for (const float shift : {0.5f, 0.36f, 0.64f, 0.2f}) {
      if (torch(landing + level * shift, foot + 2.3f)) {
        break;
      }
    }
    if (stair > 0.0f && storey < tower.to()) {
      for (const float part : {0.3f, 0.75f}) {
        for (const float shift : {0.0f, 0.06f, -0.06f}) {
          const float share = part + shift;
          if (torch(climbs + rest * share,
                    foot + share * castle.storey() + 2.2f)) {
            break;
          }
        }
      }
    } else if (stair <= 0.0f) {
      torch(landing + 0.6f, foot + 2.3f);
    }
    if (tower.rooms() && storey < tower.to()) {
      lamps.push_back({.at = {middle.x, foot + 2.6f, middle.z},
                       .reach = 5.0f,
                       .power = 0.7f});
    }
  }
}

}  // namespace nanommo
