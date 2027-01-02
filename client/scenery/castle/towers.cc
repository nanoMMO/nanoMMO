#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/shade.h"
#include "client/scenery/castle/parts.h"

namespace nanommo {

namespace {

constexpr int kSides = 32;

// All round a tower's face at a height, but for the doorways.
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
  Band(works.main, ring, ring.outer, plan.ground, kTowerFoot, quarry.stone);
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
    // Out far enough under a roof for a gargoyle's head to clear the eaves.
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

namespace {

// The stair, the floors, the lamps and the inner side of the wall of a tower.
// Turns go from 0 to 1 around it, from east through south.
//
//   landing_     climbs_                         landing_ + 1
//      |  level_   |             rest_                |
//      +-----------+----------------------------------+
//        landing     the flight up to the next storey
class TowerInside {
 public:
  TowerInside(Works& works, const Quarry& quarry, const castle::Castle& castle,
              const CastleRing& ring, std::vector<Lamp>& lamps)
      : works_(works),
        main_(works.main),
        quarry_(quarry),
        castle_(castle),
        ring_(ring),
        tower_(castle.towers(ring.tower)),
        lamps_(lamps),
        middle_{ring.x, 0.0f, ring.z},
        wall_(WallFrame::Round(middle_, ring.inner, true)),
        lowest_(tower_.lowest()),
        top_(lowest_ + tower_.floors() - 1),
        cone_(tower_.top() == castle::Tower::CONE),
        head_(cone_ ? ring.high : FloorOf(castle, top_) - 0.35f),
        seed_(900 + 50 * static_cast<uint32_t>(ring.tower)),
        stone_(quarry.stone),
        stair_(tower_.stair()),
        level_(tower_.level() / 360.0f),
        landing_(TurnAt(tower_.landing()) - level_ / 2.0f) {
    stone_.shift = {5.1f * static_cast<float>(ring.tower) + 3.0f, 0.0f};
    landing_ -= std::floor(landing_);
    climbs_ = landing_ + level_;
    rest_ = 1.0f - level_;
  }

  void Build() {
    AddWall();
    for (int storey = lowest_; storey <= top_; ++storey) {
      AddStorey(storey);
    }
    if (stair_ > 0.0f) {
      AddStair();
    }
    if (cone_) {
      AddConeFromInside();
    }
    AddLights();
  }

 private:
  static constexpr float kThick = 0.4f;
  // In meters. A narrower stair turns around a newel, without a rail.
  static constexpr float kNewel = 1.2f;
  static constexpr float kDoorway = 3.1f;

  // One step of a flight, from one turn to another.
  struct Step {
    float from = 0.0f;
    float to = 0.0f;
    float height = 0.0f;
    float rise = 0.0f;
    // Of the soffit at both ends, before the thickness.
    float under = 0.0f;
    float next = 0.0f;
  };

  Vector3 At(float turn, float radius, float v) const {
    return AtAngle(2.0f * PI * turn, radius, v);
  }

  Vector3 AtAngle(float angle, float radius, float v) const {
    return {middle_.x + radius * std::cos(angle), v,
            middle_.z + radius * std::sin(angle)};
  }

  void AddWall() {
    FaceShape shape{.u0 = 0.0f,
                    .u1 = 2.0f * PI * ring_.inner,
                    .v0 = FloorOf(castle_, lowest_),
                    .v1 = head_,
                    .step_u = 2.0f * PI * ring_.inner / kSides,
                    .step_v = 1.5f};
    for (const CastleOpening& opening : ring_.openings) {
      Gap gap = GapOf(opening, ring_.inner);
      if (opening.window()) {
        DressInside(main_, quarry_, wall_, opening, gap,
                    ring_.outer - ring_.inner,
                    seed_ + static_cast<uint32_t>(shape.gaps.size()));
        gap = gap.Inside(opening.kind == CastleOpening::Kind::kSlit ? -0.35f
                                                                    : -0.3f);
      } else {
        DressArch(works_, quarry_, wall_, gap);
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
    AddStones(main_, wall_, shape, quarry_.blocks, stone_, seed_);
    gaps_ = std::move(shape.gaps);
  }

  void AddStorey(int storey) {
    const float height = FloorOf(castle_, storey);
    const bool stairs_here =
        stair_ > 0.0f && storey > tower_.from() && storey <= tower_.to();
    if (stairs_here) {
      AddLanding(storey, height);
      return;
    }
    // With a hole for the stair that comes up through it from a cellar.
    if (stair_ > 0.0f && storey == 0 && tower_.from() < 0) {
      AddDisc(stair_, ring_.inner, landing_, level_, height + 0.02f, true,
              quarry_.flags);
      AddDisc(0.0f, stair_, 0.0f, 1.0f, height + 0.02f, true, quarry_.flags);
    } else {
      AddDisc(0.0f, ring_.inner, 0.0f, 1.0f, height + 0.02f, true,
              quarry_.flags);
    }
    if (storey > lowest_) {
      AddDisc(0.0f, ring_.inner, 0.0f, 1.0f, height - kThick, false,
              quarry_.wood);
    }
  }

  void AddLanding(int storey, float height) {
    AddDisc(stair_, ring_.inner, landing_, level_, height + 0.01f, true,
            quarry_.flags);
    AddDisc(stair_, ring_.inner, landing_, level_, height - kThick, false,
            quarry_.trim);
    AddLandingEnd(landing_, height, -1.0f);
    AddLandingEnd(climbs_, height, 1.0f);
    if (tower_.rooms() || storey == tower_.to()) {
      const Skin& floor = tower_.rooms() ? quarry_.wood : quarry_.flags;
      AddDisc(0.0f, stair_, 0.0f, 1.0f, height + 0.01f, true, floor);
      AddDisc(0.0f, stair_, 0.0f, 1.0f, height - kThick, false, quarry_.wood);
      AddFloorEdge(climbs_, rest_, height, true);
    } else {
      AddFloorEdge(landing_, level_, height, false);
    }
  }

  // A ring of floor, or of ceiling where it doesn't face `up`.
  void AddDisc(float inner, float outer, float from, float sweep, float height,
               bool up, const Skin& skin) {
    const int sides = std::max(4, static_cast<int>(std::ceil(kSides * sweep)));
    const int rings = std::max(1, static_cast<int>((outer - inner) / 1.6f));
    for (int k = 0; k < sides; ++k) {
      for (int r = 0; r < rings; ++r) {
        const auto corner = [&](int dk, int dr) {
          const float turn = from + sweep * static_cast<float>(k + dk) /
                                        static_cast<float>(sides);
          const float radius =
              std::lerp(inner, outer,
                        static_cast<float>(r + dr) / static_cast<float>(rings));
          const Vector3 at = At(turn, radius, height);
          return Masonry::Corner{
              at, {0.0f, up ? 1.0f : -1.0f, 0.0f}, {at.x, at.z}, skin.tint};
        };
        main_.Add(corner(0, 0), corner(1, 0), corner(1, 1), corner(0, 1),
                  skin.stuff);
      }
    }
  }

  void AddFloorEdge(float from, float sweep, float height, bool outward) {
    const std::vector<Vector2> profile =
        outward
            ? std::vector<Vector2>{{stair_, height - kThick}, {stair_, height}}
            : std::vector<Vector2>{{stair_, height}, {stair_, height - kThick}};
    AddLathe(main_, middle_, profile,
             std::max(4, static_cast<int>(kSides * sweep)), true, quarry_.trim,
             from, sweep);
  }

  // The end of a landing, over the stair that goes under it.
  void AddLandingEnd(float turn, float height, float side) {
    main_.AddFlat(At(turn, stair_, height - kThick), At(turn, stair_, height),
                  At(turn, ring_.inner, height),
                  At(turn, ring_.inner, height - kThick), Across(turn, side),
                  quarry_.trim);
  }

  // Along the circle at a turn, ahead for a `side` of 1.
  static Vector3 Across(float turn, float side) {
    const float angle = 2.0f * PI * turn;
    return {-std::sin(angle) * side, 0.0f, std::cos(angle) * side};
  }

  void AddStair() {
    for (int storey = tower_.from() + 1; storey <= tower_.to(); ++storey) {
      AddFlight(storey);
      if (!tower_.rooms() && stair_ > kNewel && storey < tower_.to()) {
        AddLandingRail(FloorOf(castle_, storey));
      }
    }
    if (tower_.rooms()) {
      for (int storey = tower_.from(); storey < tower_.to(); ++storey) {
        AddDrum(FloorOf(castle_, storey));
      }
    } else if (stair_ <= kNewel) {
      AddLathe(main_, middle_,
               std::vector<Vector2>{{stair_, FloorOf(castle_, tower_.from())},
                                    {stair_, FloorOf(castle_, tower_.to())}},
               12, true, stone_);
    }
    AddTopRail(FloorOf(castle_, tower_.to()));
  }

  // A turn of worn steps with a soffit under it, up to a storey.
  void AddFlight(int storey) {
    const float low = FloorOf(castle_, storey - 1);
    const float rise = castle_.storey();
    const int count = static_cast<int>(std::round(rise / 0.185f));
    const auto steps = static_cast<float>(count);
    for (int k = 0; k < count; ++k) {
      const auto nth = static_cast<float>(k);
      Step step{.from = climbs_ + rest_ * nth / steps,
                .to = climbs_ + rest_ * static_cast<float>(k + 1) / steps,
                .height = low + rise * (nth + 0.5f) / steps,
                .rise = rise / steps,
                .under = low + rise * nth / steps};
      step.next = step.under + step.rise;
      AddTread(step, Shade(quarry_.flags.tint,
                           0.96f + 0.14f * Dice(seed_, k, storey)));
      AddSoffit(step);
      if (!tower_.rooms()) {
        AddOpenSide(step);
      }
    }
  }

  // Half way between the well and the wall.
  float Half() const { return (stair_ + ring_.inner) / 2.0f; }

  // Hollow in the middle, where the feet go.
  void AddTread(const Step& step, Color tint) {
    const float half = Half();
    const float worn = step.height - 0.025f;
    Skin riser = quarry_.trim;
    riser.tint = Shade(riser.tint, 0.72f);
    const float before = step.height - step.rise;
    const Vector3 back =
        Vector3Subtract(At(step.from, half, 0.0f), At(step.to, half, 0.0f));
    for (const bool outer : {false, true}) {
      const float r0 = outer ? half : stair_;
      const float r1 = outer ? ring_.inner : half;
      const float h0 = outer ? worn : step.height;
      const float h1 = outer ? step.height : worn;
      const auto corner = [&](float turn, float radius, float v) {
        return Masonry::Corner{At(turn, radius, v),
                               {0.0f, 1.0f, 0.0f},
                               {radius, turn * 2.0f * PI * half},
                               Shade(tint, v < step.height ? 1.12f : 0.94f)};
      };
      main_.Add(corner(step.from - 0.002f, r0, h0),
                corner(step.from - 0.002f, r1, h1), corner(step.to, r1, h1),
                corner(step.to, r0, h0), quarry_.trim.stuff);
      main_.AddFlat(At(step.from, r0, before - 0.03f),
                    At(step.from, r1, before - 0.03f), At(step.from, r1, h1),
                    At(step.from, r0, h0), back, riser);
    }
  }

  void AddSoffit(const Step& step) {
    const auto corner = [&](float turn, float radius, float v) {
      return Masonry::Corner{At(turn, radius, v),
                             {0.0f, -1.0f, 0.0f},
                             {radius, turn * 2.0f * PI * Half()},
                             Shade(quarry_.trim.tint, 0.7f)};
    };
    main_.Add(corner(step.from, stair_, step.under - 0.26f),
              corner(step.from, ring_.inner, step.under - 0.26f),
              corner(step.to, ring_.inner, step.next - 0.26f),
              corner(step.to, stair_, step.next - 0.26f), quarry_.trim.stuff);
  }

  // The side of a step over the well, with the rail.
  void AddOpenSide(const Step& step) {
    const Vector3 in = Vector3Subtract({middle_.x, 0.0f, middle_.z},
                                       At(step.from, stair_, 0.0f));
    main_.AddFlat(At(step.from, stair_, step.under - 0.26f),
                  At(step.to, stair_, step.next - 0.26f),
                  At(step.to, stair_, step.height),
                  At(step.from, stair_, step.height), in, quarry_.trim);
    AddBeam(main_, At(step.from, stair_ + 0.09f, step.under + 1.05f),
            At(step.to, stair_ + 0.09f, step.next + 1.05f), 0.08f, 0.06f,
            quarry_.trim);
    AddBaluster(At((step.from + step.to) / 2.0f, stair_ + 0.09f, step.height));
  }

  void AddBaluster(Vector3 at) {
    AddLathe(
        main_, at,
        std::vector<Vector2>{
            {0.05f, 0.0f}, {0.075f, 0.3f}, {0.04f, 0.65f}, {0.055f, 1.03f}},
        5, true, quarry_.trim);
  }

  void AddLandingRail(float height) {
    constexpr int kPosts = 9;
    const float radius = stair_ + 0.09f;
    for (int k = 0; k <= kPosts; ++k) {
      const float turn = landing_ + level_ * static_cast<float>(k) / kPosts;
      const float next = landing_ + level_ * static_cast<float>(k + 1) / kPosts;
      AddBaluster(At(turn, radius, height));
      if (k < kPosts) {
        AddBeam(main_, At(turn, radius, height + 1.05f),
                At(next, radius, height + 1.05f), 0.08f, 0.06f, quarry_.trim);
      }
    }
  }

  // Round the last turn on the top floor.
  void AddTopRail(float height) {
    const int posts =
        std::max(6, static_cast<int>(2.0f * PI * stair_ * rest_ / 0.4f));
    const auto at = [&](int step, float v) {
      return At(climbs_ + rest_ * static_cast<float>(step) /
                              static_cast<float>(posts),
                stair_ - 0.1f, v);
    };
    for (int k = 0; k <= posts; ++k) {
      AddBaluster(at(k, height));
      if (k < posts) {
        AddBeam(main_, at(k, height + 1.05f), at(k + 1, height + 1.05f), 0.09f,
                0.06f, quarry_.trim);
      }
    }
  }

  // The wall around the room of a storey, with a doorway from the landing.
  void AddDrum(float foot) {
    const float inside = stair_ - 0.35f;
    const auto face = [&](float radius, bool inward, float v1) {
      const WallFrame frame = WallFrame::Round(middle_, radius, inward);
      FaceShape round{.u0 = climbs_ * 2.0f * PI * radius,
                      .u1 = (climbs_ + rest_) * 2.0f * PI * radius,
                      .v0 = foot,
                      .v1 = v1,
                      .step_u = 2.0f * PI * radius / kSides,
                      .step_v = 1.5f};
      AddFace(main_, frame, round, stone_);
      // Over the way in from the landing.
      round.u0 = landing_ * 2.0f * PI * radius;
      round.u1 = climbs_ * 2.0f * PI * radius;
      round.v0 = foot + kDoorway;
      AddFace(main_, frame, round, stone_);
    };
    face(stair_, false, foot + castle_.storey());
    face(inside, true, foot + castle_.storey() - kThick);
    for (const float turn : {landing_, climbs_}) {
      main_.AddFlat(
          At(turn, inside, foot), At(turn, stair_, foot),
          At(turn, stair_, foot + kDoorway), At(turn, inside, foot + kDoorway),
          Across(turn, turn == landing_ ? 1.0f : -1.0f), quarry_.trim);
    }
    AddLathe(main_, middle_,
             std::vector<Vector2>{{stair_, foot + kDoorway},
                                  {inside, foot + kDoorway}},
             8, true, quarry_.trim, landing_, level_);
  }

  void AddConeFromInside() {
    Skin boards = quarry_.wood;
    boards.tint = Shade(boards.tint, 0.75f);
    AddLathe(main_, middle_,
             std::vector<Vector2>{{0.4f, head_ + 0.72f * tower_.roof()},
                                  {ring_.inner + 0.05f, head_ - 0.02f}},
             kSides, true, boards);
    constexpr int kRafters = 12;
    for (int k = 0; k < kRafters; ++k) {
      const float angle = 2.0f * PI * static_cast<float>(k) / kRafters;
      AddBeam(main_, AtAngle(angle, ring_.inner - 0.1f, head_ - 0.1f),
              {middle_.x, head_ + 0.7f * tower_.roof(), middle_.z}, 0.11f,
              0.14f, quarry_.wood);
    }
    for (const float angle : {0.0f, PI / 2.0f}) {
      const Vector3 out{std::cos(angle) * ring_.inner, 0.0f,
                        std::sin(angle) * ring_.inner};
      AddBeam(main_, {middle_.x - out.x, head_ + 0.1f, middle_.z - out.z},
              {middle_.x + out.x, head_ + 0.1f, middle_.z + out.z}, 0.16f, 0.2f,
              quarry_.wood);
    }
  }

  // A torch over each landing, and one half way up each turn.
  void AddLights() {
    const int last = cone_ ? top_ : top_ - 1;
    for (int storey = stair_ > 0.0f ? std::max(lowest_, tower_.from())
                                    : lowest_;
         storey <= last; ++storey) {
      const float foot = FloorOf(castle_, storey);
      for (const float shift : {0.5f, 0.36f, 0.64f, 0.2f}) {
        if (AddTorchAt(landing_ + level_ * shift, foot + 2.3f)) {
          break;
        }
      }
      if (stair_ > 0.0f && storey < tower_.to()) {
        AddFlightTorches(foot);
      } else if (stair_ <= 0.0f) {
        AddTorchAt(landing_ + 0.6f, foot + 2.3f);
      }
      if (tower_.rooms() && storey < tower_.to()) {
        lamps_.push_back({.at = {middle_.x, foot + 2.6f, middle_.z},
                          .reach = 5.0f,
                          .power = 0.7f});
      }
    }
  }

  void AddFlightTorches(float foot) {
    for (const float part : {0.3f, 0.75f}) {
      for (const float shift : {0.0f, 0.06f, -0.06f}) {
        const float share = part + shift;
        if (AddTorchAt(climbs_ + rest_ * share,
                       foot + share * castle_.storey() + 2.2f)) {
          break;
        }
      }
    }
  }

  // False where an opening is in the way.
  bool AddTorchAt(float turn, float height) {
    const float u = 2.0f * PI * ring_.inner * (turn - std::floor(turn));
    const bool cut = std::ranges::any_of(gaps_, [&](const Gap& gap) {
      return std::abs(gap.middle - u) < gap.half + 0.35f &&
             gap.sill < height + 0.6f && gap.top > height - 0.6f;
    });
    if (!cut) {
      AddTorch(works_, quarry_, wall_.At(u, height, 0.0f), wall_.Out(u),
               lamps_);
    }
    return !cut;
  }

  Works& works_;
  Masonry& main_;
  const Quarry& quarry_;
  const castle::Castle& castle_;
  const CastleRing& ring_;
  const castle::Tower& tower_;
  std::vector<Lamp>& lamps_;
  Vector3 middle_;
  WallFrame wall_;
  int lowest_;
  int top_;
  bool cone_;
  // Of the wall, in meters.
  float head_;
  uint32_t seed_;
  Skin stone_;
  // Inner radius, or 0 without a stair.
  float stair_;
  // Turns.
  float level_;
  float landing_;
  float climbs_ = 0.0f;
  float rest_ = 0.0f;
  std::vector<Gap> gaps_;
};

}  // namespace

void AddTowerInside(Works& works, const Quarry& quarry,
                    const castle::Castle& castle, const CastleRing& ring,
                    std::vector<Lamp>& lamps) {
  TowerInside(works, quarry, castle, ring, lamps).Build();
}

}  // namespace nanommo
