#include "client/scenery/castle/courts.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <raylib.h>
#include <raymath.h>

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

void AddCourts(Works& works, const Quarry& quarry, const Courts& courts,
               Color grass) {
  constexpr float kCell = 1.0f;
  const Rectangle& ground = courts.ground();
  const float y = courts.height();
  const auto columns = static_cast<int>(ground.width / kCell);
  const auto rows = static_cast<int>(ground.height / kCell);
  for (int j = 0; j < rows; ++j) {
    for (int i = 0; i < columns; ++i) {
      const float x = ground.x + kCell * static_cast<float>(i);
      const float z = ground.y + kCell * static_cast<float>(j);
      if (!courts.Cover(x + kCell / 2.0f, z + kCell / 2.0f)) {
        continue;
      }
      constexpr float kUnder = 0.3f;
      if (courts.Built(x, z, kUnder) && courts.Built(x + kCell, z, kUnder) &&
          courts.Built(x, z + kCell, kUnder) &&
          courts.Built(x + kCell, z + kCell, kUnder)) {
        continue;
      }
      const float middle_x = x + kCell / 2.0f;
      const float middle_z = z + kCell / 2.0f;
      const bool lawn = courts.Grass(middle_x, middle_z);
      const auto corner = [&](float at_x, float at_z) {
        // Lighter and darker in places, and damp under the walls.
        const float patch = 0.5f + 0.5f * std::sin(at_x * 0.21f + 1.3f) *
                                       std::cos(at_z * 0.17f);
        const float damp = courts.Built(at_x, at_z, -0.7f) ? 0.22f : 0.0f;
        const Color tint = Tinted(lawn ? grass : quarry.flags.tint,
                                  0.86f + 0.2f * patch - damp);
        return Masonry::Corner{{at_x, y, at_z}, {0, 1, 0}, {at_x, at_z}, tint};
      };
      works.main.Add(corner(x, z), corner(x + kCell, z),
                     corner(x + kCell, z + kCell), corner(x, z + kCell),
                     lawn ? Stuff::kLawn : Stuff::kFlags);
      if (!lawn) {
        continue;
      }
      const auto kerb = [&](float way_x, float way_z) {
        const float beyond_x = middle_x + way_x * kCell;
        const float beyond_z = middle_z + way_z * kCell;
        if (!courts.Grass(beyond_x, beyond_z) &&
            !courts.Built(beyond_x, beyond_z, 0.0f)) {
          constexpr float kHalf = kCell / 2.0f;
          AddBox(
              works.main,
              {middle_x + way_x * kHalf, y + 0.03f, middle_z + way_z * kHalf},
              {way_x != 0.0f ? 0.1f : kHalf + 0.1f, 0.07f,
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
}

}  // namespace nanommo
