#include "client/scenery/castle/rotunda.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/figures/emblems.h"
#include "client/scenery/castle/masonry.h"
#include "client/scenery/castle/parts.h"
#include "client/scenery/castle/rooms.h"
#include "common/content/castle.h"

namespace nanommo {

namespace {

constexpr float kEntablature = 1.8f;
constexpr float kBeside = 1.15f;
constexpr int kSides = 48;
constexpr float kShell = 0.8f;

struct Plan {
  Plan(const campus::Room& room, float floor)
      : heights(HeightsOf(room, floor)),
        sides(static_cast<int>(room.sides())),
        columns(static_cast<int>(room.columns())),
        ring(room.ring()),
        thick(room.column_thickness() / 2.0f),
        half_side(PI / static_cast<float>(sides)),
        apothem(room.size() * std::cos(half_side) -
                room.wall_thickness() / 2.0f),
        corner(apothem / std::cos(half_side)),
        drum(ring - 0.4f * thick),
        oculus(room.oculus()) {}

  /// Column k is at sin and cos of k turns, as in RoomOf().
  Vector3 Way(float k) const {
    const float angle = 2.0f * PI * k / static_cast<float>(columns);
    return {std::sin(angle), 0.0f, std::cos(angle)};
  }
  /// Lathe turn at which a polygon has the corners of the walls.
  float turned() const { return 0.25f + 0.5f / static_cast<float>(sides); }

  RotundaHeights heights;
  int sides;
  int columns;
  float ring;
  float thick;
  float half_side;
  float apothem;
  float corner;
  float drum;
  float oculus;
};

std::vector<Vector2> Stepped(Vector2 from, Vector2 to, float step) {
  const int count = std::max(
      1, static_cast<int>(std::ceil(Vector2Distance(from, to) / step)));
  std::vector<Vector2> points;
  for (int k = 0; k <= count; ++k) {
    points.push_back(Vector2Lerp(
        from, to, static_cast<float>(k) / static_cast<float>(count)));
  }
  return points;
}

void AddFlag(Works& works, const Quarry& quarry, const Plan& plan,
             const factions::Faction& faction, Vector3 way) {
  constexpr float kHalf = 2.1f;
  constexpr float kDrop = 7.6f;
  constexpr int kFolds = 8;
  constexpr int kRows = 7;
  constexpr float kHem = 0.34f;
  const Vector3 along{way.z, 0.0f, -way.x};
  const float top = plan.heights.eaves - 0.9f;
  const auto at = [&](float x, float y, float out) {
    return Vector3{(plan.ring - out) * way.x + x * along.x, y,
                   (plan.ring - out) * way.z + x * along.z};
  };
  for (const float side : {-1.0f, 1.0f}) {
    const float x = side * (kHalf - 0.3f);
    AddBeam(works.main, at(x, top, 0.0f), at(x, plan.heights.eaves, 0.0f),
            0.03f, 0.03f, quarry.iron);
    AddLathe(works.main, at(side * (kHalf + 0.25f), top - 0.12f, 0.0f),
             std::vector<Vector2>{{0.0f, 0.0f}, {0.14f, 0.12f}, {0.0f, 0.24f}},
             8, true, quarry.gold);
  }
  AddBeam(works.main, at(-kHalf - 0.2f, top, 0.0f), at(kHalf + 0.2f, top, 0.0f),
          0.055f, 0.055f, quarry.gold);

  // From -1 to 1 across, and from 0 at the rod to 1 at the tails.
  const auto surface = [&](Vector2 share, float off) {
    // A fold to each of kFolds, straight in between.
    const float fold =
        0.05f * 2.0f / PI *
        std::asin(std::cos(PI * kFolds * (share.x + 1.0f) / 2.0f));
    const float bow = 0.22f * std::sin(PI * 0.9f * share.y);
    return at(kHalf * share.x, top - kDrop * share.y,
              fold * std::min(4.0f * share.y, 1.0f) + bow + off);
  };
  const auto low = [](float across) {
    return 1.0f - 0.14f * (1.0f - std::abs(2.0f * std::abs(across) - 1.0f));
  };
  Skin cloth = quarry.cloth;
  cloth.tint = Tinted(GetColor(faction.color()), 0.72f);
  Skin hem = quarry.cloth;
  hem.tint = EmblemInk(cloth.tint);
  const Vector3 inward = Vector3Negate(way);
  for (int k = 0; k < kFolds; ++k) {
    for (int row = 0; row <= kRows; ++row) {
      const auto corner = [&](int step, int down) {
        const float across = -1.0f + 2.0f * static_cast<float>(step) / kFolds;
        const float foot = low(across);
        const float edge = foot - kHem / kDrop;
        return surface(
            {across,
             down > kRows ? foot : edge * static_cast<float>(down) / kRows},
            0.0f);
      };
      Skin skin = row == kRows ? hem : cloth;
      skin.tint = Tinted(skin.tint, k % 2 == 0 ? 1.0f : 0.9f);
      for (const float side : {-1.0f, 1.0f}) {
        works.main.AddFlat(corner(k, row + 1), corner(k + 1, row + 1),
                           corner(k + 1, row), corner(k, row),
                           Vector3Scale(inward, side), skin);
      }
    }
  }
  TraceEmblem(
      faction.emblem(), [&](Vector2 a, Vector2 b, Vector2 c, Vector2 d) {
        constexpr float kSize = 1.3f;
        constexpr float kDown = 3.1f;
        for (const float side : {-1.0f, 1.0f}) {
          const auto sewn = [&](Vector2 point) {
            return surface(
                {kSize * point.x / kHalf, (kDown - kSize * point.y) / kDrop},
                0.06f * side);
          };
          works.main.AddFlat(sewn(a), sewn(b), sewn(c), sewn(d),
                             Vector3Scale(inward, side), hem);
        }
      });
}

void AddColumn(Works& works, const Quarry& quarry, Vector3 at, float thick,
               float tall, int sides) {
  std::vector<Vector2> shaft =
      Stepped({0.98f * thick, 0.75f}, {0.84f * thick, tall - 1.5f}, 1.6f);
  AddLathe(works.main, at,
           std::vector<Vector2>{{1.45f * thick, 0.0f},
                                {1.45f * thick, 0.3f},
                                {1.3f * thick, 0.34f},
                                {1.34f * thick, 0.48f},
                                {1.1f * thick, 0.58f},
                                {1.12f * thick, 0.7f},
                                {0.98f * thick, 0.75f}},
           sides, true, quarry.trim);
  AddLathe(works.main, at, shaft, sides, false, quarry.trim);
  AddLathe(works.main, at,
           std::vector<Vector2>{{0.84f * thick, tall - 1.5f},
                                {0.98f * thick, tall - 1.44f},
                                {0.88f * thick, tall - 1.34f},
                                {0.94f * thick, tall - 0.9f},
                                {1.4f * thick, tall - 0.32f}},
           sides, true, quarry.trim);
  // Two rows of leaves that lean out of the bell.
  for (int row = 0; row < 2; ++row) {
    for (int k = 0; k < 8; ++k) {
      const float angle =
          PI / 4.0f * (static_cast<float>(k) + 0.5f * static_cast<float>(row));
      const Vector3 out{std::cos(angle), 0.0f, std::sin(angle)};
      const Vector3 aside{-out.z, 0.0f, out.x};
      const float foot = tall - 1.32f + 0.4f * static_cast<float>(row);
      const auto leaf = [&](float r, float up, float wide) {
        return Vector3{at.x + r * thick * out.x + wide * thick * aside.x,
                       at.y + foot + up,
                       at.z + r * thick * out.z + wide * thick * aside.z};
      };
      const float from = row == 0 ? 0.92f : 1.0f;
      for (const float side : {-1.0f, 1.0f}) {
        works.fine.AddFlat(leaf(from, 0.0f, -0.24f), leaf(from, 0.0f, 0.24f),
                           leaf(from + 0.24f, 0.46f, 0.3f),
                           leaf(from + 0.24f, 0.46f, -0.3f),
                           Vector3Scale(out, side), quarry.trim);
        works.fine.AddFlat(leaf(from + 0.24f, 0.46f, -0.3f),
                           leaf(from + 0.24f, 0.46f, 0.3f),
                           leaf(from + 0.44f, 0.4f, 0.0f),
                           Vector3Scale(out, side), quarry.trim);
      }
    }
  }
  AddBox(works.main, {at.x, at.y + tall - 0.16f, at.z},
         {1.4f * thick, 0.16f, 1.4f * thick}, std::atan2(at.x, at.z),
         quarry.trim);
}

void AddFloor(Works& works, const Quarry& quarry, const Plan& plan,
              const factions::Faction& faction) {
  const Color cloth = GetColor(faction.color());
  Skin band = quarry.trim;
  band.tint = Tinted(cloth, 0.55f);
  Skin dark = quarry.flags;
  dark.tint = Tinted(dark.tint, 0.72f);
  Skin pale = quarry.trim;
  const float medallion = 6.4f;
  const auto paved = [&](float outer, float inner, const Skin& skin) {
    AddLathe(works.main, {0.0f, plan.heights.floor, 0.0f},
             Stepped({outer, 0.0f}, {inner, 0.0f}, 1.8f), kSides, true, skin);
  };
  paved(plan.corner, plan.ring + 1.9f, quarry.flags);
  paved(plan.ring + 1.9f, plan.ring + 1.5f, band);
  paved(plan.ring + 1.5f, plan.ring - 1.5f, dark);
  paved(plan.ring - 1.5f, plan.ring - 1.9f, band);
  paved(plan.ring - 1.9f, medallion + 5.0f, quarry.flags);
  paved(medallion + 5.0f, medallion + 0.9f, dark);
  paved(medallion + 0.9f, medallion, pale);
  paved(medallion, 0.0f, band);
  Skin inlay = quarry.trim;
  inlay.tint = EmblemInk(band.tint);
  TraceEmblem(faction.emblem(),
              [&](Vector2 a, Vector2 b, Vector2 c, Vector2 d) {
                constexpr float kSize = 5.0f;
                const auto laid = [&](Vector2 point) {
                  return Vector3{kSize * point.x, plan.heights.floor + 0.015f,
                                 -kSize * point.y};
                };
                works.main.AddFlat(laid(a), laid(b), laid(c), laid(d),
                                   {0.0f, 1.0f, 0.0f}, inlay);
              });
}

void AddWalls(Works& works, const Quarry& quarry, const Plan& plan,
              const std::function<void(const WallFrame&, const Gap&)>& glaze) {
  const float floor = plan.heights.floor;
  const float eaves = plan.heights.eaves;
  const float length = 2.0f * plan.corner * std::sin(plan.half_side);
  const Gap window{.middle = length / 2.0f,
                   .half = 1.7f,
                   .sill = floor + 4.2f,
                   .spring = eaves - 4.0f,
                   .top = eaves - 1.5f};
  for (int k = 0; k < plan.sides; ++k) {
    const float middle = 2.0f * plan.half_side * static_cast<float>(k);
    const Vector3 out{-std::sin(middle), 0.0f, -std::cos(middle)};
    const Vector3 along{out.z, 0.0f, -out.x};
    const WallFrame frame =
        WallFrame::Flat({-plan.apothem * out.x - along.x * length / 2.0f, 0.0f,
                         -plan.apothem * out.z - along.z * length / 2.0f},
                        along, out);
    Skin stone = quarry.stone;
    stone.shift = {13.7f * static_cast<float>(k), 0.0f};
    AddFace(works.main, frame,
            {.u0 = 0.0f,
             .u1 = length,
             .v0 = floor,
             .v1 = eaves,
             .gaps = {window},
             .step_u = 2.0f,
             .step_v = 1.6f},
            stone);
    glaze(frame, window);
  }
  // The plinth and the cornice, which goes round the top of the walls.
  const auto trim = [&](std::vector<Vector2> profile, float from) {
    for (Vector2& point : profile) {
      point.x = plan.corner - point.x;
    }
    AddLathe(works.main, {0.0f, from, 0.0f}, profile, plan.sides, false,
             quarry.trim, plan.turned());
  };
  trim({{0.0f, 1.3f}, {0.14f, 1.2f}, {0.14f, 1.05f}, {0.2f, 0.0f}}, floor);
  trim({{0.7f, 0.0f},
        {0.62f, -0.18f},
        {0.3f, -0.4f},
        {0.22f, -0.7f},
        {0.0f, -0.8f}},
       eaves);
}

void AddDome(Works& works, const Quarry& quarry, const Plan& plan,
             const std::function<void(const WallFrame&, const Gap&)>& glaze) {
  const RotundaHeights& heights = plan.heights;
  const float beam = plan.thick * kBeside;
  const Vector3 axis{};
  // Over the aisle.
  std::vector<Vector2> vault;
  constexpr int kArc = 7;
  for (int k = 0; k <= kArc; ++k) {
    const float share = static_cast<float>(k) / kArc;
    vault.push_back({std::lerp(plan.ring + beam, plan.corner, share),
                     heights.eaves + 1.7f * std::sin(PI * share)});
  }
  AddLathe(works.main, axis, vault, kSides, true, quarry.plaster);
  // Beam and frieze on the columns.
  const float in = plan.ring - beam;
  const float out = plan.ring + beam;
  const float top = heights.eaves + kEntablature;
  AddLathe(works.main, axis,
           std::vector<Vector2>{{plan.drum - 0.1f, top + 0.02f},
                                {in - 0.55f, top},
                                {in - 0.5f, top - 0.2f},
                                {in - 0.12f, top - 0.45f},
                                {in, top - 0.5f},
                                {in, top - 1.15f},
                                {in - 0.1f, top - 1.2f},
                                {in, top - 1.3f},
                                {in, heights.eaves},
                                {out, heights.eaves},
                                {out, top}},
           kSides, false, quarry.trim);
  // Drum.
  const WallFrame round = WallFrame::Round(axis, plan.drum, true);
  FaceShape face{.u0 = 0.0f,
                 .u1 = 2.0f * PI * plan.drum,
                 .v0 = top,
                 .v1 = heights.dome,
                 .step_u = 2.0f * PI * plan.drum / kSides,
                 .step_v = 1.8f};
  for (int k = 0; k < plan.columns; ++k) {
    const Vector3 way = plan.Way(static_cast<float>(k) + 0.5f);
    float turn = std::atan2(way.z, way.x);
    turn += turn < 0.0f ? 2.0f * PI : 0.0f;
    face.gaps.push_back({.middle = turn * plan.drum,
                         .half = 1.5f,
                         .sill = top + 1.1f,
                         .spring = heights.dome - 2.9f,
                         .top = heights.dome - 0.9f});
  }
  AddFace(works.main, round, face, quarry.stone);
  for (const Gap& gap : face.gaps) {
    glaze(round, gap);
  }

  const auto on_dome = [&](float share, float inset) {
    const float most = std::acos(plan.oculus / plan.drum);
    const float angle = most * share;
    const float rise = (heights.crown - heights.dome) / std::sin(most);
    return Vector2{(plan.drum - inset) * std::cos(angle),
                   heights.dome + (rise - inset) * std::sin(angle)};
  };
  constexpr int kRows = 6;
  constexpr int kSteps = 12;
  std::vector<Vector2> shell;
  for (int k = kSteps; k >= 0; --k) {
    shell.push_back(on_dome(static_cast<float>(k) / kSteps, 0.0f));
  }
  AddLathe(works.main, axis, shell, kSides, true, quarry.plaster);
  // Coffers between ribs and hoops.
  for (int k = 0; k < plan.columns; ++k) {
    const Vector3 way = plan.Way(static_cast<float>(k));
    const Vector3 between = plan.Way(static_cast<float>(k) + 0.5f);
    const auto at = [&](const Vector3& along, Vector2 point) {
      return Vector3{point.x * along.x, point.y, point.x * along.z};
    };
    for (int step = 0; step < kSteps; ++step) {
      const float share = static_cast<float>(step) / kSteps;
      AddBeam(works.main, at(way, on_dome(share, 0.12f)),
              at(way, on_dome(share + 1.02f / kSteps, 0.12f)),
              0.62f * (1.0f - 0.6f * share), 0.28f, quarry.trim);
    }
    for (int row = 0; row + 1 < kRows; ++row) {
      const float share = (static_cast<float>(row) + 0.5f) / kRows;
      const Vector3 rose = at(between, on_dome(share, 0.12f));
      const float size = 0.95f * (1.0f - 0.7f * share);
      const Vector3 middle{0.0f, heights.dome, 0.0f};
      const Vector3 inward = Vector3Normalize(Vector3Subtract(middle, rose));
      const Vector3 aside{between.z, 0.0f, -between.x};
      const Vector3 up = Vector3CrossProduct(aside, inward);
      constexpr int kPetals = 8;
      for (int petal = 0; petal < kPetals; ++petal) {
        const auto rim = [&](float step, float r) {
          const float angle = 2.0f * PI * step / kPetals;
          return Vector3Add(rose,
                            Vector3Add(Vector3Scale(aside, r * std::cos(angle)),
                                       Vector3Scale(up, r * std::sin(angle))));
        };
        const auto step = static_cast<float>(petal);
        works.fine.AddFlat(rim(step, 0.45f * size), rim(step + 0.5f, size),
                           rim(step + 1.0f, 0.45f * size),
                           Vector3Add(rose, Vector3Scale(inward, 0.25f * size)),
                           inward, quarry.gold);
      }
    }
  }
  for (int row = 0; row <= kRows; ++row) {
    const float share = static_cast<float>(row) / kRows;
    const float wide = 0.028f * (1.0f - 0.4f * share);
    AddLathe(
        works.main, axis,
        std::vector<Vector2>{on_dome(std::min(share + wide, 1.0f), -0.05f),
                             on_dome(std::min(share + wide, 1.0f), 0.42f),
                             on_dome(std::max(share - wide, 0.0f), 0.42f),
                             on_dome(std::max(share - wide, 0.0f), -0.05f)},
        kSides, false, quarry.trim);
  }
  // The oculus, through the thickness of the dome.
  AddLathe(works.main, axis,
           std::vector<Vector2>{{plan.oculus - 0.3f, heights.crown + kShell},
                                {plan.oculus - 0.3f, heights.crown - 0.35f},
                                {plan.oculus + 0.5f, heights.crown - 0.45f}},
           kSides, false, quarry.gold);
}

// Lamps on a hoop of iron, on chains from the dome.
void AddHoop(Works& works, const Quarry& quarry, Vector3 at, float ceiling,
             std::vector<Lamp>& lamps) {
  constexpr float kRadius = 2.4f;
  constexpr float kKnot = 2.4f;
  constexpr int kLamps = 12;
  AddLathe(works.main, at,
           std::vector<Vector2>{{kRadius - 0.09f, 0.0f},
                                {kRadius + 0.09f, 0.0f},
                                {kRadius + 0.09f, 0.26f},
                                {kRadius - 0.09f, 0.26f},
                                {kRadius - 0.09f, 0.0f}},
           24, false, quarry.gold);
  const Vector3 knot{at.x, at.y + kKnot, at.z};
  for (int k = 0; k < kLamps; ++k) {
    const float angle = 2.0f * PI * static_cast<float>(k) / kLamps;
    const Vector3 foot{at.x + kRadius * std::cos(angle), at.y + 0.26f,
                       at.z + kRadius * std::sin(angle)};
    AddLathe(works.main, foot,
             std::vector<Vector2>{
                 {0.05f, 0.0f}, {0.17f, 0.1f}, {0.2f, 0.2f}, {0.0f, 0.16f}},
             8, true, quarry.iron);
    AddFlame(works, quarry, {foot.x, foot.y + 0.14f, foot.z}, 0.5f, 0.2f);
    if (k % 3 == 0) {
      AddBeam(works.main, foot, knot, 0.03f, 0.03f, quarry.iron);
      const Vector3 out{std::cos(angle), 0.0f, std::sin(angle)};
      lamps.push_back(
          {.at = {foot.x + 0.4f * out.x, foot.y + 0.6f, foot.z + 0.4f * out.z},
           .reach = 19.0f,
           .power = 0.6f});
    }
  }
  AddBeam(works.main, knot, {at.x, ceiling, at.z}, 0.05f, 0.05f, quarry.iron);
}

Works ShellOf(const Quarry& quarry, const Plan& plan, float bottom) {
  const RotundaHeights& heights = plan.heights;
  Works works;
  const float out = plan.corner + 1.5f;
  const float ridge = heights.eaves + kEntablature + 1.4f;
  AddLathe(works.main, {},
           std::vector<Vector2>{{out, bottom}, {out, heights.eaves + 1.6f}},
           plan.sides, false, quarry.stone, plan.turned());
  AddLathe(works.main, {},
           std::vector<Vector2>{{out + 0.4f, heights.eaves + 1.5f},
                                {plan.drum + kShell, ridge}},
           plan.sides, false, quarry.slate, plan.turned());
  AddLathe(works.main, {},
           std::vector<Vector2>{{plan.drum + kShell, ridge - 1.0f},
                                {plan.drum + kShell, heights.dome + kShell}},
           kSides, true, quarry.stone);
  constexpr int kSteps = 10;
  std::vector<Vector2> dome;
  const float radius = plan.drum + kShell;
  const float most = std::acos(plan.oculus / radius);
  for (int k = 0; k <= kSteps; ++k) {
    const float angle = most * static_cast<float>(k) / kSteps;
    dome.push_back(
        {radius * std::cos(angle), heights.dome + kShell +
                                       (heights.crown - heights.dome) *
                                           std::sin(angle) / std::sin(most)});
  }
  AddLathe(works.main, {}, dome, kSides, true, quarry.slate);
  return works;
}

}  // namespace

RotundaHeights HeightsOf(const campus::Room& room, float floor) {
  RotundaHeights heights{.floor = floor};
  heights.eaves = floor + room.column_height();
  heights.dome = heights.eaves + kEntablature + room.drum_height();
  heights.crown = heights.dome + room.dome_height();
  return heights;
}

float CeilingAt(const campus::Room& room, const RotundaHeights& heights,
                float from_axis) {
  if (from_axis >= room.ring() || room.ring() <= 0.0f) {
    return heights.eaves;
  }
  const float share = from_axis / room.ring();
  return heights.dome +
         (heights.crown - heights.dome) * std::sqrt(1.0f - share * share);
}

CastleModel RotundaOf(const campus::Campus& campus,
                      const factions::Faction& faction, float floor,
                      float bottom) {
  const Plan plan(campus.lobby(), floor);
  const Quarry quarry(campus.lobby_look());
  CastleModel model;
  Works works;
  std::vector<Daylight> daylight;
  AddFloor(works, quarry, plan, faction);
  const auto glaze = [&](const WallFrame& frame, const Gap& gap) {
    constexpr float kDeep = 0.7f;
    const Gap glass = gap.Inside(0.25f);
    AddReveal(works.main, frame, gap, glass, 0.0f, -kDeep, quarry.trim);
    AddPane(works.main, frame, glass, -kDeep, quarry.pane);
    const std::vector<Vector2> line = gap.Outline();
    AddMould(works.main, frame, line, false,
             std::vector<Vector2>{{-0.02f, 0.0f},
                                  {0.0f, 0.1f},
                                  {0.16f, 0.16f},
                                  {0.3f, 0.08f},
                                  {0.4f, 0.0f}},
             quarry.trim);
    daylight.push_back(
        {.at = frame.At(gap.middle, (gap.sill + gap.top) / 2.0f, 0.1f),
         .in = frame.Out(gap.middle),
         .area = 1.6f * 2.0f * gap.half * (gap.top - gap.sill)});
  };
  AddWalls(works, quarry, plan, glaze);
  AddDome(works, quarry, plan, glaze);
  const float tall = campus.lobby().column_height();
  for (int k = 0; k < plan.columns; ++k) {
    const Vector3 way = plan.Way(static_cast<float>(k));
    AddColumn(works, quarry,
              Vector3{plan.ring * way.x, floor, plan.ring * way.z}, plan.thick,
              tall, 16);
    const float face = plan.ring - 0.97f * plan.thick;
    AddTorch(works, quarry, {face * way.x, floor + 3.2f, face * way.z},
             Vector3Negate(way), model.lamps);
    AddFlag(works, quarry, plan, faction,
            plan.Way(static_cast<float>(k) + 0.5f));
  }
  for (int k = 0; k < plan.sides; ++k) {
    const float angle = 2.0f * plan.half_side * (static_cast<float>(k) + 0.5f);
    const Vector3 way{std::sin(angle), 0.0f, std::cos(angle)};
    const float at = plan.corner - 0.15f;
    AddColumn(works, quarry, {at * way.x, floor, at * way.z}, 0.6f, tall, 12);
    if (k % 2 == 0) {
      AddTorch(works, quarry,
               {(at - 0.58f) * way.x, floor + 3.2f, (at - 0.58f) * way.z},
               Vector3Negate(way), model.lamps);
    }
  }
  constexpr int kHoops = 4;
  for (int k = 0; k < kHoops; ++k) {
    const float angle = PI / 4.0f + 2.0f * PI * static_cast<float>(k) / kHoops;
    const float from_axis = 0.48f * plan.ring;
    AddHoop(works, quarry,
            {from_axis * std::sin(angle), floor + 8.5f,
             from_axis * std::cos(angle)},
            CeilingAt(campus.lobby(), plan.heights, from_axis), model.lamps);
  }
  // The oculus lights the floor from about the height of the eaves, since Bake
  // takes daylight from nearby alone.
  daylight.push_back({.at = {0.0f, plan.heights.eaves, 0.0f},
                      .in = {0.0f, -1.0f, 0.0f},
                      .area = PI * plan.oculus * plan.oculus});
  const float whole = plan.heights.crown - floor;
  Bake(works.main, model.lamps, daylight, CastlePlan(), whole);
  Bake(works.fine, model.lamps, daylight, CastlePlan(), whole);
  model.parts.push_back({.works = std::move(works), .inside = true});
  model.parts.push_back({.works = ShellOf(quarry, plan, bottom)});
  model.rooms.push_back({{-plan.corner, floor - 1.0f, -plan.corner},
                         {plan.corner, plan.heights.crown, plan.corner}});
  return model;
}

}  // namespace nanommo
