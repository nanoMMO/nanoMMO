#include "common/terrain/house_rooms.h"

#include <array>
#include <cmath>
#include <utility>
#include <vector>

namespace nanommo {

namespace {

// Of the colliders of the walls, in from the front. With Storeys::kBody it
// leaves a body as much room outside as Footprint::room.
constexpr float kInset = 0.1f;
// More than a stride of Storeys::Clear().
constexpr float kThick = 0.12f;
// Of the doorway beyond the drawn jambs, to each side.
constexpr float kBeside = 0.2f;
// Of the floors under one another, which leaves no gap between them.
constexpr float kLap = 0.05f;
// From the steps to the way in.
constexpr float kBefore = 0.5f;
// Of the walls into the ground.
constexpr float kDeep = 3.0f;

}  // namespace

std::pair<float, float> HouseRoom::From(float at_x, float at_z) const {
  const float dx = at_x - x;
  const float dz = at_z - z;
  const float cosine = std::cos(yaw);
  const float sine = std::sin(yaw);
  return {dx * cosine + dz * sine, dx * sine - dz * cosine};
}

std::pair<float, float> HouseRoom::At(float across, float ahead) const {
  const float cosine = std::cos(yaw);
  const float sine = std::sin(yaw);
  return {x + across * cosine + ahead * sine,
          z + across * sine - ahead * cosine};
}

bool HouseRoom::Has(float at_x, float at_z, float grow) const {
  const auto [across, ahead] = From(at_x, at_z);
  return std::abs(across) <= half_x - kWall + grow &&
         std::abs(ahead) <= half_z - kWall + grow;
}

StoreyPlan PlanOf(const HouseRoom& room, const GroundHeight& ground) {
  StoreyPlan plan;
  plan.cutaway = true;
  const std::array<float, 2> along = {std::cos(room.yaw), std::sin(room.yaw)};
  const auto corner = [&room](float across, float ahead) {
    const auto [x, z] = room.At(across, ahead);
    return std::array<float, 2>{x, z};
  };
  const float half_x = room.half_x - kInset;
  const float back = kInset - room.half_z;
  const float front = room.half_z;
  const float foot = room.half_z + room.stoop_out;
  const float left = room.door - room.stoop;
  const float right = room.door + room.stoop;

  plan.floors.push_back(
      {.hole = true,
       .outline = {corner(-half_x, back), corner(half_x, back),
                   corner(half_x, front - kInset),
                   corner(right, front - kInset), corner(right, foot),
                   corner(left, foot), corner(left, front - kInset),
                   corner(-half_x, front - kInset)}});
  const std::array<float, 2> from = corner(room.door, foot);
  const std::array<float, 2> to = corner(room.door, front);
  plan.floors.push_back(
      {.storey = HouseRoom::kStorey,
       .x0 = from[0],
       .z0 = from[1],
       .x1 = to[0],
       .z1 = to[1],
       .rise = Floor::Rise::kAlong,
       .outline = {corner(left, foot), corner(right, foot),
                   corner(right, front - kLap), corner(left, front - kLap)},
       .profile = {ground(from[0], from[1]), room.level}});
  plan.floors.push_back(
      {.storey = HouseRoom::kStorey,
       .low = room.level,
       .outline = {corner(-half_x, back), corner(half_x, back),
                   corner(half_x, front), corner(-half_x, front)}});

  const auto wall = [&](float across0, float across1, float ahead0,
                        float ahead1, float low, float high, bool carries) {
    const auto [x, z] =
        room.At((across0 + across1) / 2.0f, (ahead0 + ahead1) / 2.0f);
    plan.solids.push_back({.x = x,
                           .z = z,
                           .half_x = (across1 - across0) / 2.0f,
                           .half_z = (ahead1 - ahead0) / 2.0f,
                           .low = low,
                           .high = high,
                           .carries = carries,
                           .along = along});
  };
  const float low = room.level - kDeep;
  const float ceiling = room.level + room.ceiling;
  const float face = front - kInset;
  wall(-half_x, half_x, back, back + kThick, low, ceiling, false);
  wall(-half_x, kThick - half_x, back, face, low, ceiling, false);
  wall(half_x - kThick, half_x, back, face, low, ceiling, false);
  const float gap = room.opening + kBeside;
  wall(-half_x, room.door - gap, face - kThick, face, low, ceiling, false);
  wall(room.door + gap, half_x, face - kThick, face, low, ceiling, false);
  wall(room.door - gap, room.door + gap, face - kThick, face,
       room.level + room.lintel, ceiling, false);
  // The storeys above and the roof, up to the highest ridge.
  const float top = room.level - room.floor + room.top;
  wall(-half_x, half_x, back, face, ceiling, top, false);

  // Rain ends on the upper one.
  const auto [x, z] = room.At(0.0f, (back + face) / 2.0f);
  for (const float height : {ceiling, top}) {
    plan.covers.push_back({.x = x,
                           .z = z,
                           .half_x = half_x,
                           .half_z = (face - back) / 2.0f,
                           .eaves = height,
                           .ridge = height,
                           .along = along});
  }
  plan.ways_in.push_back(corner(room.door, foot + kBefore));
  plan.lattice = {.x = from[0], .z = from[1], .along = along};
  return plan;
}

}  // namespace nanommo
