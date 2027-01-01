#include "client/scenery/castle/courts.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/shade.h"
#include "client/render/steps.h"
#include "client/scenery/castle/cobbles.h"
#include "common/content/castle.h"
#include "common/terrain/terrain.h"

namespace nanommo {

namespace {

bool Has(const Rectangle& rectangle, float x, float z) {
  return x > rectangle.x && x < rectangle.x + rectangle.width &&
         z > rectangle.y && z < rectangle.y + rectangle.height;
}

struct Extent {
  float x0 = 1e9f;
  float z0 = 1e9f;
  float x1 = -1e9f;
  float z1 = -1e9f;

  void Reach(float x, float z, float round) {
    x0 = std::min(x0, x - round);
    z0 = std::min(z0, z - round);
    x1 = std::max(x1, x + round);
    z1 = std::max(z1, z + round);
  }
};

// In meters, how far under the walls the paving goes on.
constexpr float kUnder = 0.3f;

// In meters, how far the lanes go on past the paving, for their ends not to
// thin out on it.
constexpr float kPast = 1.0f;

class CourtBed : public CobbleBed {
 public:
  explicit CourtBed(const Courts& courts) : courts_(courts) {}

  float Height(float /*x*/, float /*z*/) const override {
    return courts_.height();
  }
  bool Covered(Vector2 at) const override {
    // In meters, about a quarter of a cobble, for few of them to stand over a
    // lawn's kerb.
    constexpr float kIn = 0.12f;
    return !courts_.Cover(at.x, at.y) || courts_.Built(at.x, at.y, kUnder) ||
           courts_.Grass(at.x - kIn, at.y - kIn) ||
           courts_.Grass(at.x + kIn, at.y - kIn) ||
           courts_.Grass(at.x - kIn, at.y + kIn) ||
           courts_.Grass(at.x + kIn, at.y + kIn);
  }
  Color StoneAt(Vector2 at, Color usual) const override {
    return Shade(usual, Worn(at.x, at.y));
  }
  // By the walls, where few feet go.
  float Moss(Vector2 at) const override {
    return courts_.Built(at.x, at.y, -0.5f)   ? 0.55f
           : courts_.Built(at.x, at.y, -1.1f) ? 0.22f
                                              : 0.03f;
  }

  // Lighter and darker in places, and damp under the walls.
  float Worn(float x, float z) const {
    const float patch =
        0.5f + 0.5f * std::sin(x * 0.21f + 1.3f) * std::cos(z * 0.17f);
    return 0.86f + 0.2f * patch - (courts_.Built(x, z, -0.7f) ? 0.22f : 0.0f);
  }

 private:
  const Courts& courts_;
};

class DeckBed : public CobbleBed {
 public:
  explicit DeckBed(const castle::Castle& castle)
      : bridge_(castle.bridge()),
        ground_(castle.crag().height()),
        from_(castle.z() + castle.bridge().z0()) {}

  float from() const { return from_; }
  float to() const { return from_ + bridge_.z1() - bridge_.z0(); }

  float Height(float /*x*/, float z) const override {
    const float past = std::max(z - from_ - bridge_.level(), 0.0f);
    return ground_ + 0.02f +
           bridge_.height() * past /
               (bridge_.z1() - bridge_.z0() - bridge_.level());
  }
  bool Covered(Vector2 at) const override {
    return at.y < from_ || at.y > to();
  }

 private:
  const castle::Bridge& bridge_;
  float ground_;
  float from_;
};

}  // namespace

Courts::Courts(const castle::Castle& castle) {
  const CastlePlan plan = PlanOf(castle);
  height_ = plan.ground;
  crag_ = CragOf(castle);
  Extent walls;
  for (const castle::Wing& wing : castle.wings()) {
    const castle::Rect& in = wing.in();
    wings_.push_back({castle.x() + in.x0(), castle.z() + in.z0(),
                      in.x1() - in.x0(), in.z1() - in.z0()});
    walls.Reach(castle.x() + in.x0(), castle.z() + in.z0(), 0.0f);
    walls.Reach(castle.x() + in.x1(), castle.z() + in.z1(), 0.0f);
  }
  walls_ = {walls.x0, walls.z0, walls.x1 - walls.x0, walls.z1 - walls.z0};
  Extent all = walls;
  for (const CastleRing& ring : plan.rings) {
    towers_.push_back({ring.x, ring.z, ring.outer});
    all.Reach(ring.x, ring.z, ring.outer);
  }
  const auto down = [](float at) {
    return Terrain::kCell * std::floor(at / Terrain::kCell);
  };
  const auto up = [](float at) {
    return Terrain::kCell * std::ceil(at / Terrain::kCell);
  };
  ground_ = {down(all.x0), down(all.z0), up(all.x1) - down(all.x0),
             up(all.z1) - down(all.z0)};
  constexpr float kWayIn = 9.0f;
  way_in_ = {castle.x() + castle.bridge().x() - kWayIn / 2.0f, walls.z1 - 1.0f,
             kWayIn, 60.0f};
  if (castle.has_bridge()) {
    const float end = up(castle.z() + castle.bridge().z0());
    ground_.height = std::max(ground_.height, end - ground_.y);
  }
  for (const CastleFitting& fitting : plan.fittings) {
    if (fitting.kind == castle::Fitting::LAWN) {
      lawns_.push_back({fitting.x - fitting.width / 2.0f,
                        fitting.z - fitting.depth / 2.0f, fitting.width,
                        fitting.depth});
    } else if (fitting.kind == castle::Fitting::FOUNTAIN) {
      constexpr float kRoundIt = 3.6f;
      fountains_.push_back(
          {fitting.x, fitting.z, fitting.width / 2.0f + kRoundIt});
    }
  }
}

bool Courts::Cover(float x, float z) const {
  if (!Has(ground_, x, z)) {
    return false;
  }
  const auto across = [](float at, float middle, float half) {
    const float low = Terrain::kCell * std::floor(at / Terrain::kCell);
    return std::max(std::abs(low - middle),
                    std::abs(low + Terrain::kCell - middle)) -
           half;
  };
  const float beyond_x =
      std::max(across(x, crag_.x, crag_.half_x) + crag_.corner, 0.0f);
  const float beyond_z =
      std::max(across(z, crag_.z, crag_.half_z) + crag_.corner, 0.0f);
  return std::hypot(beyond_x, beyond_z) <= crag_.corner;
}

bool Courts::Grass(float x, float z) const {
  if (Has(way_in_, x, z)) {
    return false;
  }
  if (!Has(walls_, x, z)) {
    return true;
  }
  return std::ranges::any_of(
             lawns_, [&](const Rectangle& lawn) { return Has(lawn, x, z); }) &&
         std::ranges::none_of(fountains_, [&](const Vector3& fountain) {
           return std::hypot(x - fountain.x, z - fountain.y) < fountain.z;
         });
}

bool Courts::Built(float x, float z, float in) const {
  return std::ranges::any_of(
             wings_,
             [&](const Rectangle& wing) {
               return Has({wing.x + in, wing.y + in, wing.width - 2.0f * in,
                           wing.height - 2.0f * in},
                          x, z);
             }) ||
         std::ranges::any_of(towers_, [&](const Vector3& tower) {
           return std::hypot(x - tower.x, z - tower.y) < tower.z - in;
         });
}

void AddCourts(CastleModel& model, const Quarry& quarry, const Courts& courts,
               Color grass) {
  constexpr float kCell = 1.0f;
  constexpr float kCobble = 0.46f;
  const Rectangle& ground = courts.ground();
  const float y = courts.height();
  const CourtBed bed(courts);
  Works lawns;
  std::vector<Slab> slabs;
  const auto columns = static_cast<int>(ground.width / kCell);
  const auto rows = static_cast<int>(ground.height / kCell);
  for (int j = 0; j < rows; ++j) {
    for (int i = 0; i < columns; ++i) {
      const float x = ground.x + kCell * static_cast<float>(i);
      const float z = ground.y + kCell * static_cast<float>(j);
      if (!courts.Cover(x + kCell / 2.0f, z + kCell / 2.0f)) {
        continue;
      }
      if (courts.Built(x, z, kUnder) && courts.Built(x + kCell, z, kUnder) &&
          courts.Built(x, z + kCell, kUnder) &&
          courts.Built(x + kCell, z + kCell, kUnder)) {
        continue;
      }
      const float middle_x = x + kCell / 2.0f;
      const float middle_z = z + kCell / 2.0f;
      const bool lawn = courts.Grass(middle_x, middle_z);
      const auto tint = [&](float at_x, float at_z) {
        return Shade(lawn ? grass : quarry.flags.tint, bed.Worn(at_x, at_z));
      };
      if (!lawn) {
        slabs.push_back(
            {.corners = {{{x, y, z},
                          {x + kCell, y, z},
                          {x + kCell, y, z + kCell},
                          {x, y, z + kCell}}},
             .tints = {tint(x, z), tint(x + kCell, z),
                       tint(x + kCell, z + kCell), tint(x, z + kCell)}});
        continue;
      }
      const auto corner = [&](float at_x, float at_z) {
        return Masonry::Corner{
            {at_x, y, at_z}, {0, 1, 0}, {at_x, at_z}, tint(at_x, at_z)};
      };
      lawns.main.Add(corner(x, z), corner(x + kCell, z),
                     corner(x + kCell, z + kCell), corner(x, z + kCell),
                     Stuff::kLawn);
      const auto kerb = [&](float way_x, float way_z) {
        const float beyond_x = middle_x + way_x * kCell;
        const float beyond_z = middle_z + way_z * kCell;
        if (!courts.Grass(beyond_x, beyond_z) &&
            !courts.Built(beyond_x, beyond_z, 0.0f)) {
          constexpr float kHalf = kCell / 2.0f;
          // Down to the bed of the cobbles.
          AddBox(
              lawns.main,
              {middle_x + way_x * kHalf, y + 0.01f, middle_z + way_z * kHalf},
              {way_x != 0.0f ? 0.1f : kHalf + 0.1f, 0.09f,
               way_z != 0.0f ? 0.1f : kHalf + 0.1f},
              0.0f, quarry.trim);
        }
      };
      kerb(1.0f, 0.0f);
      kerb(-1.0f, 0.0f);
      kerb(0.0f, 1.0f);
      kerb(0.0f, -1.0f);
    }
  }
  model.parts.push_back({.works = std::move(lawns)});

  world::Paving paving = PavingOf(quarry, kCobble);
  for (const Vector3& fountain : courts.fountains()) {
    world::Square& square = *paving.add_squares();
    square.set_x(fountain.x);
    square.set_z(fountain.y);
    square.set_across(2.0f * fountain.z);
  }
  // One lane as wide as the courts, whose cobbles the bed keeps off the lawns.
  world::Lane& lane = *paving.add_lanes();
  lane.set_width(ground.height + 2.0f * kPast);
  for (const float x : {ground.x - kPast, ground.x + ground.width + kPast}) {
    world::Place& place = *lane.add_route();
    place.set_x(x);
    place.set_z(ground.y + ground.height / 2.0f);
  }
  AddCobbles(model, bed, paving, slabs, false);
}

void AddDeck(CastleModel& model, const Quarry& quarry,
             const castle::Castle& castle) {
  constexpr float kCobble = 0.46f;
  constexpr float kStep = 2.0f;
  constexpr int kAcross = 4;
  const DeckBed bed(castle);
  std::vector<Slab> slabs;
  const float x = castle.x() + castle.bridge().x();
  const float wide = castle.bridge().width();
  const auto lay = [&](float z0, float z1) {
    for (int k = 0; k < kAcross; ++k) {
      Slab slab;
      const auto corner = [&](std::size_t at, int side, float z) {
        const float share = static_cast<float>(side) / kAcross - 0.5f;
        const float px = x + share * wide;
        slab.corners[at] = {px, bed.Height(px, z), z};
        // Trodden down the middle.
        slab.tints[at] = Shade(quarry.flags.tint,
                               0.86f + 0.3f * (1.0f - 2.0f * std::abs(share)));
      };
      corner(0, k, z0);
      corner(1, k, z1);
      corner(2, k + 1, z1);
      corner(3, k + 1, z0);
      slabs.push_back(slab);
    }
  };
  for (const float z : Steps(bed.from(), bed.to() - 0.01f, kStep)) {
    lay(z, std::min(z + kStep, bed.to()));
  }
  world::Paving paving = PavingOf(quarry, kCobble);
  world::Lane& lane = *paving.add_lanes();
  lane.set_width(wide);
  for (const float z : {bed.from() - kPast, bed.to() + kPast}) {
    world::Place& place = *lane.add_route();
    place.set_x(x);
    place.set_z(z);
  }
  AddCobbles(model, bed, paving, slabs, false);
}

}  // namespace nanommo
