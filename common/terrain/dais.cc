#include "common/terrain/dais.h"

#include <array>

namespace nanommo {

namespace {

// Of the solids into the ground.
constexpr float kDeep = 3.0f;
// From the stairs to the way in.
constexpr float kBefore = 0.5f;

}  // namespace

std::array<Place, 4> Dais::Pillars() const {
  const float out = half - pillar / 2.0f;
  return {{{.x = middle.x - out, .z = middle.z - out},
           {.x = middle.x + out, .z = middle.z - out},
           {.x = middle.x + out, .z = middle.z + out},
           {.x = middle.x - out, .z = middle.z + out}}};
}

std::array<Place, 8> Dais::Posts() const {
  const float out = half + post / 2.0f;
  const float aside = beside() - post / 2.0f;
  return {{{.x = middle.x - aside, .z = middle.z - out},
           {.x = middle.x + aside, .z = middle.z - out},
           {.x = middle.x + out, .z = middle.z - aside},
           {.x = middle.x + out, .z = middle.z + aside},
           {.x = middle.x + aside, .z = middle.z + out},
           {.x = middle.x - aside, .z = middle.z + out},
           {.x = middle.x - out, .z = middle.z + aside},
           {.x = middle.x - out, .z = middle.z - aside}}};
}

StoreyPlan PlanOf(const Dais& dais, float floor) {
  StoreyPlan plan;
  const auto [x, z] = dais.middle;
  const float half = dais.half;
  const float beside = dais.stairs / 2.0f;
  const float top = floor + dais.rise;
  // The stairs to the west, the east, the north and the south.
  const std::array<Floor, 4> stairs = {{
      {.x0 = x - dais.reach(),
       .z0 = z - beside,
       .x1 = x - half,
       .z1 = z + beside,
       .low = floor,
       .high = top,
       .rise = Floor::Rise::kEast},
      {.x0 = x + half,
       .z0 = z - beside,
       .x1 = x + dais.reach(),
       .z1 = z + beside,
       .low = top,
       .high = floor,
       .rise = Floor::Rise::kEast},
      {.x0 = x - beside,
       .z0 = z - dais.reach(),
       .x1 = x + beside,
       .z1 = z - half,
       .low = floor,
       .high = top,
       .rise = Floor::Rise::kSouth},
      {.x0 = x - beside,
       .z0 = z + half,
       .x1 = x + beside,
       .z1 = z + dais.reach(),
       .low = top,
       .high = floor,
       .rise = Floor::Rise::kSouth},
  }};
  const Floor square{.x0 = x - half,
                     .z0 = z - half,
                     .x1 = x + half,
                     .z1 = z + half,
                     .low = top,
                     .high = top};
  const auto lay = [&plan](Floor part) {
    Floor hole = part;
    hole.hole = true;
    plan.floors.push_back(hole);
    part.storey = Dais::kStorey;
    plan.floors.push_back(part);
  };
  for (const Floor& flight : stairs) {
    lay(flight);
  }
  lay(square);

  plan.solids.push_back({.x = x,
                         .z = z,
                         .half_x = half,
                         .half_z = half,
                         .low = floor - kDeep,
                         .high = top});
  const auto stand = [&](const Place& at, float wide, float height) {
    plan.solids.push_back({.x = at.x,
                           .z = at.z,
                           .half_x = wide / 2.0f,
                           .half_z = wide / 2.0f,
                           .low = floor - kDeep,
                           .high = top + height,
                           .carries = false});
  };
  for (const Place& pillar : dais.Pillars()) {
    stand(pillar, dais.pillar, dais.pillar_height);
  }
  if (dais.post > 0.0f) {
    for (const Place& post : dais.Posts()) {
      stand(post, dais.post, dais.post_height);
    }
  }
  const float way = dais.reach() + kBefore;
  plan.ways_in = {{x - way, z}, {x + way, z}, {x, z - way}, {x, z + way}};
  return plan;
}

}  // namespace nanommo
