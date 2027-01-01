#include "client/scenery/castle/atrium.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/figures/emblems.h"
#include "client/render/shade.h"
#include "client/scenery/castle/cobbles.h"
#include "client/scenery/castle/masonry.h"
#include "client/scenery/castle/parts.h"
#include "client/scenery/castle/rooms.h"
#include "client/scenery/paving.h"
#include "common/content/campus.h"
#include "common/content/castle.h"

namespace nanommo {

namespace {

constexpr float kEntablature = 1.8f;
constexpr float kBeside = 1.15f;
constexpr int kRound = 48;
constexpr float kMedallion = 6.4f;
constexpr float kShell = 0.8f;

struct Plan {
  Plan(const campus::Room& room, float floor)
      : heights(HeightsOf(room, floor)),
        sides(static_cast<int>(room.sides())),
        columns(static_cast<int>(room.columns())),
        ring(room.ring()),
        thick(room.column_thickness() / 2.0f),
        half_side(PI / static_cast<float>(sides)),
        wall(room.size() * std::cos(half_side) - room.wall_thickness() / 2.0f),
        bay(2.0f * ring * std::tan(half_side) * static_cast<float>(sides) /
            static_cast<float>(columns)),
        drum(ring - 0.4f * thick),
        oculus(room.oculus()) {}

  /// Column k is at `ring` of these, as in RoomOf().
  Vector3 Way(float k) const {
    const Place at = AlongWalls(room_sides(), k / static_cast<float>(columns));
    return {at.x, 0.0f, at.z};
  }
  /// The side that column k stands along. A corner belongs to the next one.
  int SideOf(float k) const {
    return static_cast<int>(std::floor(k * static_cast<float>(sides) /
                                           static_cast<float>(columns) +
                                       0.5f)) %
           sides;
  }
  /// From the middle to the middle of a side, a meter long.
  Vector3 Out(int side) const {
    const float angle = 2.0f * half_side * static_cast<float>(side);
    return {std::sin(angle), 0.0f, std::cos(angle)};
  }
  /// To the right of who looks from the middle at a side.
  Vector3 Along(int side) const {
    const Vector3 out = Out(side);
    return {out.z, 0.0f, -out.x};
  }
  /// The distance from the middle to the walls of a room through the point.
  float Reach(Vector2 at) const {
    float reach = 0.0f;
    for (int side = 0; side < sides; ++side) {
      const Vector3 out = Out(side);
      reach = std::max(reach, at.x * out.x + at.y * out.z);
    }
    return reach;
  }
  uint32_t room_sides() const { return static_cast<uint32_t>(sides); }

  AtriumHeights heights;
  int sides;
  int columns;
  /// From the middle to the rows of columns, and to the face of the walls.
  float ring;
  float thick;
  float half_side;
  float wall;
  /// Between two columns.
  float bay;
  float drum;
  float oculus;
};

// A profile led round the room along its walls, by the distance from the middle
// to a side and the height, in pieces of up to kPiece for the light on them.
void AddRound(Masonry& masonry, const Plan& plan, float from,
              const std::vector<Vector2>& profile, const Skin& skin) {
  constexpr float kPiece = 3.0f;
  const float slope = std::tan(plan.half_side);
  float up = 0.0f;
  for (std::size_t p = 0; p + 1 < profile.size(); ++p) {
    const Vector2 a = profile[p];
    const Vector2 b = profile[p + 1];
    const float length = Vector2Distance(a, b);
    // Out of the profile's left when it goes up.
    const Vector2 face = Vector2Normalize({b.y - a.y, -(b.x - a.x)});
    const float half = std::max(a.x, b.x) * slope;
    const int pieces =
        std::max(1, static_cast<int>(std::ceil(2.0f * half / kPiece)));
    for (int side = 0; side < plan.sides; ++side) {
      const Vector3 out = plan.Out(side);
      const Vector3 along = plan.Along(side);
      const auto corner = [&](const Vector2& point, int piece, float v) {
        const float share =
            2.0f * static_cast<float>(piece) / static_cast<float>(pieces) -
            1.0f;
        const float aside = share * point.x * slope;
        return Masonry::Corner{
            {point.x * out.x + aside * along.x, from + point.y,
             point.x * out.z + aside * along.z},
            {face.x * out.x, face.y, face.x * out.z},
            Vector2Add(
                {share * half + 2.0f * half * static_cast<float>(side), v},
                skin.shift),
            skin.tint};
      };
      for (int k = 0; k < pieces; ++k) {
        masonry.Add(corner(a, k + 1, up), corner(a, k, up),
                    corner(b, k, up + length), corner(b, k + 1, up + length),
                    skin.stuff);
      }
    }
    up += length;
  }
}

// The middles of windows along a side, over the bays, clear of its corners.
std::vector<float> Bays(const Plan& plan, float half) {
  constexpr float kClear = 2.8f;
  std::vector<float> bays;
  const int most = static_cast<int>(std::lround((half - kClear) / plan.bay));
  for (int k = -most; k < most; ++k) {
    bays.push_back((static_cast<float>(k) + 0.5f) * plan.bay);
  }
  return bays;
}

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
             const factions::Faction& faction, float k) {
  constexpr float kDrop = 6.9f;
  constexpr float kHalf = kFlagHalf * kDrop;
  constexpr int kFolds = 8;
  constexpr int kRows = 7;
  const Vector3 middle = Vector3Scale(plan.Way(k), plan.ring);
  const Vector3 way = plan.Out(plan.SideOf(k));
  const Vector3 along = plan.Along(plan.SideOf(k));
  const float top = plan.heights.eaves - 0.9f;
  const auto at = [&](float x, float y, float in) {
    return Vector3{middle.x - in * way.x + x * along.x, y,
                   middle.z - in * way.z + x * along.z};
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
  Skin cloth = quarry.cloth;
  cloth.tint = Shade(GetColor(faction.color()), 0.72f);
  Skin thread = quarry.cloth;
  thread.tint = EmblemInk(cloth.tint);
  const Vector3 inward = Vector3Negate(way);
  TraceFlag(faction.emblem(), kFolds, kRows,
            [&](const std::array<Vector2, 4>& quad, Thread part) {
              const bool sewn = part == Thread::kEmblem;
              Skin skin = part == Thread::kCloth ? cloth : thread;
              if (!sewn) {
                const float fold = kFolds * (quad[0].x + 1.0f) / 2.0f;
                skin.tint =
                    Shade(skin.tint, std::lround(fold) % 2 == 0 ? 1.0f : 0.9f);
              }
              for (const float side : {-1.0f, 1.0f}) {
                const float off = sewn ? 0.06f * side : 0.0f;
                works.main.AddFlat(surface(quad[0], off), surface(quad[1], off),
                                   surface(quad[2], off), surface(quad[3], off),
                                   Vector3Scale(inward, side), skin);
              }
            });
}

void AddColumn(Works& works, const Quarry& quarry, Vector3 at, float yaw,
               float thick, float tall, int sides, uint32_t seed) {
  AddLathe(works.main, at,
           std::vector<Vector2>{{1.45f * thick, 0.0f},
                                {1.45f * thick, 0.3f},
                                {1.3f * thick, 0.34f},
                                {1.34f * thick, 0.48f},
                                {1.1f * thick, 0.58f},
                                {1.12f * thick, 0.7f},
                                {0.98f * thick, 0.75f}},
           sides, true, quarry.trim);
  AddShaft(works.main, at,
           std::vector<Vector2>{{0.98f * thick, 0.75f},
                                {0.96f * thick, 0.4f * tall},
                                {0.84f * thick, tall - 1.5f}},
           quarry.stones, seed);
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
         {1.4f * thick, 0.16f, 1.4f * thick}, yaw, quarry.trim);
}

// Bands of cobbles in the faction's color on both sides of the columns, and
// darker ones between them and round the medallion.
class FloorBed : public CobbleBed {
 public:
  FloorBed(const Plan& plan, const Quarry& quarry, Color band)
      : plan_(plan), quarry_(quarry), band_(band) {}

  float Height(float /*x*/, float /*z*/) const override {
    return plan_.heights.floor;
  }
  bool Covered(Vector2 at) const override {
    return Vector2Length(at) < kMedallion + 0.2f ||
           plan_.Reach(at) > plan_.wall + 0.5f;
  }
  Color StoneAt(Vector2 at, Color usual) const override {
    const float from_axis = Vector2Length(at);
    const float from_ring = std::abs(plan_.Reach(at) - plan_.ring);
    if (from_ring > 1.4f && from_ring < 2.2f) {
      return band_;
    }
    if (from_axis < kMedallion + 0.9f) {
      return quarry_.trim.tint;
    }
    return from_ring < 1.5f || from_axis < kMedallion + 5.0f
               ? Shade(usual, 0.76f)
               : usual;
  }

 private:
  const Plan& plan_;
  const Quarry& quarry_;
  Color band_;
};

void AddFloor(CastleModel& model, Works& works, const Quarry& quarry,
              const Plan& plan, const factions::Faction& faction) {
  constexpr float kCobble = 0.46f;
  Skin band = quarry.plain;
  band.tint = Shade(GetColor(faction.color()), 0.55f);
  const Color mortar = Shade(quarry.stones.mortar, 0.72f);
  world::Paving paving = PavingOf(quarry, kCobble);
  paving.set_joint(static_cast<uint32_t>(ColorToInt(mortar)));
  // Past the walls, for the cobbles along them to be whole ones.
  paving.add_squares()->set_across(
      2.0f * (plan.wall / std::cos(plan.half_side) + 1.5f));
  AddCobbles(model, FloorBed(plan, quarry, band.tint), paving, {}, true);
  Skin bed = quarry.plain;
  bed.tint = mortar;
  const Vector3 middle{0.0f, plan.heights.floor, 0.0f};
  AddRound(works.main, plan, plan.heights.floor,
           Stepped({plan.wall, -kBedUnder}, {0.0f, -kBedUnder}, 1.8f), bed);
  AddLathe(works.main, middle,
           std::vector<Vector2>{{kMedallion, -kBedUnder}, {kMedallion, 0.0f}},
           kRound, true, band);
  AddLathe(works.main, middle, Stepped({kMedallion, 0.0f}, {0.0f, 0.0f}, 1.8f),
           kRound, true, band);
  Skin inlay = quarry.plain;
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

using Glaze = std::function<void(const WallFrame&, const Gap&)>;

// The faces of a room's sides towards its middle, with a window over each bay.
void AddSides(Works& works, const Quarry& quarry, const Plan& plan, float reach,
              float low, float high, const Gap& window, const Glaze& glaze) {
  const float half = reach * std::tan(plan.half_side);
  for (int side = 0; side < plan.sides; ++side) {
    const Vector3 out = plan.Out(side);
    const Vector3 along = Vector3Negate(plan.Along(side));
    const WallFrame frame = WallFrame::Flat(
        Vector3Subtract(Vector3Scale(out, reach), Vector3Scale(along, half)),
        along, Vector3Negate(out));
    FaceShape face{.u0 = 0.0f,
                   .u1 = 2.0f * half,
                   .v0 = low,
                   .v1 = high,
                   .step_u = 2.0f,
                   .step_v = 1.6f};
    for (const float middle : Bays(plan, half)) {
      face.gaps.push_back(window);
      face.gaps.back().middle = half + middle;
    }
    AddStones(works.main, frame, face, quarry.blocks, {},
              700u + static_cast<uint32_t>(side));
    for (const Gap& gap : face.gaps) {
      glaze(frame, gap);
    }
  }
}

void AddWalls(Works& works, const Quarry& quarry, const Plan& plan,
              const Glaze& glaze) {
  const float floor = plan.heights.floor;
  const float eaves = plan.heights.eaves;
  AddSides(works, quarry, plan, plan.wall, floor, eaves,
           {.half = 1.7f,
            .sill = floor + 4.2f,
            .spring = eaves - 4.0f,
            .top = eaves - 1.5f},
           glaze);
  // The plinth and the cornice, which goes round the top of the walls.
  const auto trim = [&](std::vector<Vector2> profile, float from) {
    for (Vector2& point : profile) {
      point.x = plan.wall - point.x;
    }
    AddRound(works.main, plan, from, profile, quarry.trim);
  };
  trim({{0.0f, 1.3f}, {0.14f, 1.2f}, {0.14f, 1.05f}, {0.2f, 0.0f}}, floor);
  trim({{0.7f, 0.0f},
        {0.62f, -0.18f},
        {0.3f, -0.4f},
        {0.22f, -0.7f},
        {0.0f, -0.8f}},
       eaves);
}

// Half columns against the walls, across from those of the rows, and one in
// each corner.
void AddHalfColumns(Works& works, const Quarry& quarry, const Plan& plan,
                    float tall, std::vector<Lamp>& lamps) {
  constexpr float kThick = 0.6f;
  constexpr float kSunk = 0.1f;
  const float floor = plan.heights.floor;
  const float reach = plan.wall - kSunk;
  const float half = plan.wall * std::tan(plan.half_side);
  const int most = static_cast<int>((half - 2.0f) / plan.bay);
  uint32_t seed = 950;
  for (int side = 0; side < plan.sides; ++side) {
    const Vector3 out = plan.Out(side);
    const Vector3 along = plan.Along(side);
    const float yaw = std::atan2(out.x, out.z);
    for (int k = -most; k <= most; ++k) {
      const float aside = static_cast<float>(k) * plan.bay;
      const auto at = [&](float from_middle, float up) {
        return Vector3{from_middle * out.x + aside * along.x, floor + up,
                       from_middle * out.z + aside * along.z};
      };
      AddColumn(works, quarry, at(reach, 0.0f), yaw, kThick, tall, 12, ++seed);
      if (k % 2 != 0) {
        AddTorch(works, quarry, at(reach - 0.58f, 3.2f), Vector3Negate(out),
                 lamps);
      }
    }
    // Deep enough in the corner that players don't stand in it.
    const float deep = plan.wall + 0.12f;
    const Vector3 corner =
        Vector3Add(Vector3Scale(out, deep),
                   Vector3Scale(along, deep * std::tan(plan.half_side)));
    AddColumn(works, quarry, {corner.x, floor, corner.z}, yaw, kThick, tall, 12,
              ++seed);
  }
}

void AddDome(Works& works, const Quarry& quarry, const Plan& plan,
             const Glaze& glaze) {
  const AtriumHeights& heights = plan.heights;
  const float beam = plan.thick * kBeside;
  // Over the aisle.
  std::vector<Vector2> vault;
  constexpr int kArc = 7;
  for (int k = 0; k <= kArc; ++k) {
    const float share = static_cast<float>(k) / kArc;
    vault.push_back({std::lerp(plan.ring + beam, plan.wall, share),
                     heights.eaves + 1.7f * std::sin(PI * share)});
  }
  AddRound(works.main, plan, 0.0f, vault, quarry.plaster);
  // Beam and frieze on the columns.
  const float in = plan.ring - beam;
  const float out = plan.ring + beam;
  const float top = heights.eaves + kEntablature;
  AddRound(works.main, plan, 0.0f,
           {{plan.drum - 0.1f, top + 0.02f},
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
           quarry.trim);
  // Drum.
  AddSides(works, quarry, plan, plan.drum, top, heights.dome,
           {.half = 1.5f,
            .sill = top + 1.1f,
            .spring = heights.dome - 2.9f,
            .top = heights.dome - 0.9f},
           glaze);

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
  AddRound(works.main, plan, 0.0f, shell, quarry.plaster);
  // Coffers between ribs and hoops.
  for (int k = 0; k < plan.columns; ++k) {
    const Vector3 way = plan.Way(static_cast<float>(k));
    const Vector3 between = plan.Way(static_cast<float>(k) + 0.5f);
    const int side = plan.SideOf(static_cast<float>(k) + 0.5f);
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
      const Vector2 facing =
          Vector2Subtract(on_dome(share, 1.0f), on_dome(share, 0.0f));
      const Vector3 inward =
          Vector3Normalize(Vector3Add(Vector3Scale(plan.Out(side), facing.x),
                                      Vector3{0.0f, facing.y, 0.0f}));
      const Vector3 aside = plan.Along(side);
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
    AddRound(works.main, plan, 0.0f,
             {on_dome(std::min(share + wide, 1.0f), -0.05f),
              on_dome(std::min(share + wide, 1.0f), 0.42f),
              on_dome(std::max(share - wide, 0.0f), 0.42f),
              on_dome(std::max(share - wide, 0.0f), -0.05f)},
             quarry.trim);
  }
  // The oculus, through the thickness of the dome.
  AddRound(works.main, plan, 0.0f,
           {{plan.oculus - 0.3f, heights.crown + kShell},
            {plan.oculus - 0.3f, heights.crown - 0.35f},
            {plan.oculus + 0.5f, heights.crown - 0.45f}},
           quarry.gold);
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
  const AtriumHeights& heights = plan.heights;
  Works works;
  const float out = plan.wall + 1.5f;
  const float ridge = heights.eaves + kEntablature + 1.4f;
  AddRound(works.main, plan, 0.0f, {{out, bottom}, {out, heights.eaves + 1.6f}},
           quarry.stone);
  AddRound(works.main, plan, 0.0f,
           {{out + 0.4f, heights.eaves + 1.5f}, {plan.drum + kShell, ridge}},
           quarry.slate);
  AddRound(works.main, plan, 0.0f,
           {{plan.drum + kShell, ridge - 1.0f},
            {plan.drum + kShell, heights.dome + kShell}},
           quarry.stone);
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
  AddRound(works.main, plan, 0.0f, dome, quarry.slate);
  return works;
}

}  // namespace

AtriumHeights HeightsOf(const campus::Room& room, float floor) {
  AtriumHeights heights{.floor = floor};
  heights.eaves = floor + room.column_height();
  heights.dome = heights.eaves + kEntablature + room.drum_height();
  heights.crown = heights.dome + room.dome_height();
  return heights;
}

float CeilingAt(const campus::Room& room, const AtriumHeights& heights,
                float reach) {
  if (reach >= room.ring() || room.ring() <= 0.0f) {
    return heights.eaves;
  }
  const float share = reach / room.ring();
  return heights.dome +
         (heights.crown - heights.dome) * std::sqrt(1.0f - share * share);
}

CastleModel AtriumOf(const campus::Campus& campus,
                     const factions::Faction& faction, float floor,
                     float bottom) {
  const Plan plan(campus.lobby(), floor);
  const Quarry quarry(campus.lobby_look());
  CastleModel model;
  Works works;
  std::vector<Daylight> daylight;
  AddFloor(model, works, quarry, plan, faction);
  const Glaze glaze = [&](const WallFrame& frame, const Gap& gap) {
    constexpr float kDeep = 0.7f;
    const Gap glass = gap.Inside(0.25f);
    AddReveal(works.main, frame, gap, glass, 0.0f, -kDeep, quarry.trim);
    AddPane(works.main, frame, glass, -kDeep,
            Glazed(Stuff::kStainedPane, glass, CastleOpening::Kind::kLancet,
                   500u + static_cast<uint32_t>(daylight.size())));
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
    const Vector3 at = Vector3Scale(plan.Way(static_cast<float>(k)), plan.ring);
    const Vector3 way = Vector3Normalize(at);
    AddColumn(works, quarry, {at.x, floor, at.z}, 0.0f, plan.thick, tall, 16,
              900u + static_cast<uint32_t>(k));
    const Vector3 out = plan.Out(plan.SideOf(static_cast<float>(k)));
    // From a corner, towards the middle of the room.
    const bool corner = std::abs(Vector3DotProduct(way, out) -
                                 std::cos(plan.half_side)) < 0.01f;
    const Vector3 in = Vector3Negate(corner ? way : out);
    const float face = 0.97f * plan.thick;
    AddTorch(works, quarry,
             {at.x + face * in.x, floor + 3.2f, at.z + face * in.z}, in,
             model.lamps);
    AddFlag(works, quarry, plan, faction, static_cast<float>(k) + 0.5f);
  }
  AddHalfColumns(works, quarry, plan, tall, model.lamps);
  constexpr int kHoops = 4;
  for (int k = 0; k < kHoops; ++k) {
    const Place way =
        AlongWalls(kHoops, (static_cast<float>(k) + 0.5f) / kHoops);
    const Vector2 at{0.42f * plan.ring * way.x, 0.42f * plan.ring * way.z};
    AddHoop(works, quarry, {at.x, floor + 8.5f, at.y},
            CeilingAt(campus.lobby(), plan.heights, plan.Reach(at)),
            model.lamps);
  }
  // The oculus lights the floor from about the height of the eaves, since Bake
  // takes daylight from nearby alone.
  daylight.push_back({.at = {0.0f, plan.heights.eaves, 0.0f},
                      .in = {0.0f, -1.0f, 0.0f},
                      .area = 4.0f * plan.oculus * plan.oculus});
  const float whole = plan.heights.crown - floor;
  model.parts.push_back({.works = std::move(works), .inside = true});
  for (CastleModel::Part& part : model.parts) {
    Bake(part.works, model.lamps, daylight, CastlePlan(), {}, whole);
  }
  model.parts.push_back({.works = ShellOf(quarry, plan, bottom)});
  const float corner = plan.wall / std::cos(plan.half_side);
  const float reach = plan.sides == 4 ? plan.wall : corner;
  model.rooms.push_back(
      {{-reach, floor - 1.0f, -reach}, {reach, plan.heights.crown, reach}});
  return model;
}

}  // namespace nanommo
