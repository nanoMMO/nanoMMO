#include "common/terrain/storeys.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "absl/log/check.h"

namespace nanommo {

namespace {

// Meters.
constexpr float kCell = 4.0f;
constexpr float kMargin = 0.6f;
constexpr float kStride = 0.1f;
// Thickness of a floor for Clear(). Meters.
constexpr float kSlab = 0.35f;

constexpr float kNone = std::numeric_limits<float>::quiet_NaN();

// Overlap between the parts of a ring, in turns.
constexpr float kLap = 1e-4f;

// std::hypot can differ between standard libraries.
float Length(float x, float z) { return std::sqrt(x * x + z * z); }

struct Box {
  float x0;
  float z0;
  float x1;
  float z1;
};

Box BoxOf(const Floor& floor) {
  if (floor.round) {
    return {floor.middle_x - floor.outer, floor.middle_z - floor.outer,
            floor.middle_x + floor.outer, floor.middle_z + floor.outer};
  }
  return {floor.x0, floor.z0, floor.x1, floor.z1};
}

Box BoxOf(const Obstacle& solid) {
  const float half_x = solid.round ? solid.outer : solid.half_x;
  const float half_z = solid.round ? solid.outer : solid.half_z;
  return {solid.x - half_x, solid.z - half_z, solid.x + half_x,
          solid.z + half_z};
}

Box BoxOf(const Doorway& door) {
  const float half_x = door.along_x ? door.reach : door.half;
  const float half_z = door.along_x ? door.half : door.reach;
  return {door.x - half_x, door.z - half_z, door.x + half_x, door.z + half_z};
}

Box BoxOf(const Cover& cover) {
  return {cover.x - cover.half_x, cover.z - cover.half_z,
          cover.x + cover.half_x, cover.z + cover.half_z};
}

}  // namespace

float TurnOf(float x, float z) {
  const float across = std::abs(x);
  const float down = std::abs(z);
  const float most = std::max(across, down);
  if (most <= 0.0f) {
    return 0.0f;
  }
  const float t = std::min(across, down) / most;
  const float s = t * t;
  // Polynomial approximation of atan, scaled to turns.
  float turn =
      t *
      (0.99986601f +
       s * (-0.33029950f +
            s * (0.18014100f + s * (-0.08513300f + s * 0.02083510f)))) *
      0.15915494f;
  if (down > across) {
    turn = 0.25f - turn;
  }
  if (x < 0.0f) {
    turn = 0.5f - turn;
  }
  if (z < 0.0f) {
    turn = 1.0f - turn;
  }
  return turn >= 1.0f ? 0.0f : turn;
}

bool Floor::Has(float x, float z) const {
  if (!round) {
    return x >= x0 && x <= x1 && z >= z0 && z <= z1;
  }
  const float dx = x - middle_x;
  const float dz = z - middle_z;
  const float out = Length(dx, dz);
  if (out < inner || out > outer) {
    return false;
  }
  if (sweep >= 1.0f) {
    return true;
  }
  float turn = TurnOf(dx, dz) - from;
  turn -= std::floor(turn);
  return turn <= sweep + kLap || turn >= 1.0f - kLap;
}

float Floor::Height(float x, float z) const {
  float share = 0.0f;
  switch (rise) {
    case Rise::kNone:
      return low;
    case Rise::kEast:
      share = (x - x0) / (x1 - x0);
      break;
    case Rise::kSouth:
      share = (z - z0) / (z1 - z0);
      break;
    case Rise::kTurn: {
      float turn = TurnOf(x - middle_x, z - middle_z) - from;
      turn -= std::floor(turn);
      share = turn >= 1.0f - kLap ? 0.0f : turn / sweep;
      break;
    }
  }
  return low + (high - low) * std::clamp(share, 0.0f, 1.0f);
}

float Obstacle::Away(float at_x, float at_z) const {
  const float dx = at_x - x;
  const float dz = at_z - z;
  if (round) {
    const float out = Length(dx, dz);
    const float off = std::max({out - outer, inner - out, 0.0f});
    if (sweep >= 1.0f) {
      return off;
    }
    float turn = TurnOf(dx, dz) - from;
    turn -= std::floor(turn);
    if (turn <= sweep) {
      return off;
    }
    // Distance to the nearer end of the arc. Sine by its Taylor series.
    const float left = std::min(turn - sweep, 1.0f - turn);
    const float arc = std::min(left, 0.25f) * 6.2831853f;
    const float sine =
        arc * (1.0f - arc * arc / 6.0f + arc * arc * arc * arc / 120.0f);
    return Length(off, out * sine);
  }
  return Length(std::max(std::abs(dx) - half_x, 0.0f),
                std::max(std::abs(dz) - half_z, 0.0f));
}

std::optional<float> Cover::Height(float at_x, float at_z) const {
  const float across = std::abs(at_x - x) / half_x;
  const float down = std::abs(at_z - z) / half_z;
  if (across > 1.0f || down > 1.0f) {
    return std::nullopt;
  }
  float share = 0.0f;
  switch (kind) {
    case Kind::kFlat:
      break;
    case Kind::kGableX:
      share = 1.0f - down;
      break;
    case Kind::kGableZ:
      share = 1.0f - across;
      break;
    case Kind::kHipped: {
      // Equal pitch on all four sides.
      const float half = std::min(half_x, half_z);
      share = std::min((1.0f - across) * half_x, (1.0f - down) * half_z) / half;
      break;
    }
    case Kind::kCone: {
      const float out = Length(across, down);
      if (out > 1.0f) {
        return std::nullopt;
      }
      share = 1.0f - out;
      break;
    }
  }
  return eaves + (ridge - eaves) * share;
}

Storeys::Storeys(StoreyPlan plan) : plan_(std::move(plan)) {
  constexpr float kFar = std::numeric_limits<float>::max();
  bounds_ = {kFar, kFar, -kFar, -kFar};
  const auto grow = [this](const Box& box) {
    bounds_.x0 = std::min(bounds_.x0, box.x0 - 1.0f);
    bounds_.z0 = std::min(bounds_.z0, box.z0 - 1.0f);
    bounds_.x1 = std::max(bounds_.x1, box.x1 + 1.0f);
    bounds_.z1 = std::max(bounds_.z1, box.z1 + 1.0f);
  };
  std::set<int> storeys;
  for (const Floor& floor : plan_.floors) {
    CHECK(floor.storey >= kLowest && floor.storey < kLowest + kMost)
        << "storey " << floor.storey << " is outside the " << kMost << " from "
        << kLowest;
    grow(BoxOf(floor));
    if (!floor.hole) {
      storeys.insert(floor.storey);
    }
  }
  for (const Obstacle& solid : plan_.solids) {
    grow(BoxOf(solid));
  }
  if (plan_.floors.empty() && plan_.solids.empty()) {
    bounds_ = {};
  }
  storeys_.assign(storeys.begin(), storeys.end());
  across_ = static_cast<int>(std::ceil((bounds_.x1 - bounds_.x0) / kCell)) + 1;
  down_ = static_cast<int>(std::ceil((bounds_.z1 - bounds_.z0) / kCell)) + 1;
  const std::size_t cells =
      static_cast<std::size_t>(across_) * static_cast<std::size_t>(down_);
  const auto place = [&](const auto& parts,
                         std::vector<std::vector<uint16_t>>& in) {
    in.resize(cells);
    for (std::size_t k = 0; k < parts.size(); ++k) {
      const Box box = BoxOf(parts[k]);
      const int left =
          std::clamp(static_cast<int>((box.x0 - kMargin - bounds_.x0) / kCell),
                     0, across_ - 1);
      const int right =
          std::clamp(static_cast<int>((box.x1 + kMargin - bounds_.x0) / kCell),
                     0, across_ - 1);
      const int top =
          std::clamp(static_cast<int>((box.z0 - kMargin - bounds_.z0) / kCell),
                     0, down_ - 1);
      const int bottom =
          std::clamp(static_cast<int>((box.z1 + kMargin - bounds_.z0) / kCell),
                     0, down_ - 1);
      for (int j = top; j <= bottom; ++j) {
        for (int i = left; i <= right; ++i) {
          in[j * across_ + i].push_back(static_cast<uint16_t>(k));
        }
      }
    }
  };
  place(plan_.floors, floors_in_);
  place(plan_.solids, solids_in_);
  place(plan_.doorways, doorways_in_);
  place(plan_.covers, covers_in_);
}

int Storeys::CellOf(float x, float z) const {
  if (!bounds_.Has(x, z)) {
    return -1;
  }
  return static_cast<int>((z - bounds_.z0) / kCell) * across_ +
         static_cast<int>((x - bounds_.x0) / kCell);
}

Storeys::Heights Storeys::At(float x, float z, bool swims) const {
  Heights heights;
  heights.fill(kNone);
  heights[-kLowest] = 0.0f;
  const int cell = CellOf(x, z);
  if (cell < 0) {
    return heights;
  }
  for (const uint16_t k : floors_in_[cell]) {
    const Floor& floor = plan_.floors[k];
    if (floor.Has(x, z) && !(swims && floor.spans)) {
      heights[floor.storey - kLowest] = floor.hole ? kNone : floor.Height(x, z);
    }
  }
  return heights;
}

std::optional<float> Storeys::Height(int storey, float x, float z) const {
  if (storey == 0 || storey < kLowest || storey >= kLowest + kMost) {
    return std::nullopt;
  }
  // Protocol positions are rounded to centimeters and can miss the edge.
  constexpr float kPast = 0.02f;
  constexpr std::array<std::array<float, 2>, 9> kAround = {{
      {0.0f, 0.0f},
      {kPast, 0.0f},
      {-kPast, 0.0f},
      {0.0f, kPast},
      {0.0f, -kPast},
      {kPast, kPast},
      {-kPast, kPast},
      {kPast, -kPast},
      {-kPast, -kPast},
  }};
  for (const auto& [dx, dz] : kAround) {
    const float height = At(x + dx, z + dz)[storey - kLowest];
    if (!std::isnan(height)) {
      return height;
    }
  }
  return std::nullopt;
}

bool Storeys::GroundOpen(float x, float z, bool swims) const {
  return !std::isnan(At(x, z, swims)[-kLowest]);
}

std::optional<Storeys::Footing> Storeys::Find(int storey, float height, float x,
                                              float z, float ground,
                                              bool swims) const {
  Heights heights = At(x, z, swims);
  if (!std::isnan(heights[-kLowest])) {
    heights[-kLowest] = ground;
  }
  std::optional<Footing> found;
  float nearest = kStep;
  for (int k = 0; k < kMost; ++k) {
    if (std::isnan(heights[k])) {
      continue;
    }
    const float apart = std::abs(heights[k] - height);
    const bool own = k + kLowest == storey;
    if (apart < nearest || (apart == nearest && own)) {
      nearest = apart;
      found = {.storey = k + kLowest, .height = heights[k]};
    }
  }
  return found;
}

Storeys::Footing Storeys::Under(float height, float x, float z,
                                float ground) const {
  const Heights heights = At(x, z);
  Footing under{.storey = 0, .height = ground};
  bool open = !std::isnan(heights[-kLowest]) && ground <= height + kStep;
  for (int k = 0; k < kMost; ++k) {
    if (k != -kLowest && !std::isnan(heights[k]) &&
        heights[k] <= height + kStep && (!open || heights[k] > under.height)) {
      open = true;
      under = {.storey = k + kLowest, .height = heights[k]};
    }
  }
  return under;
}

std::optional<float> Storeys::Through(float x, float z, float height,
                                      float room) const {
  const int cell = CellOf(x, z);
  if (cell < 0) {
    return std::nullopt;
  }
  for (const uint16_t k : doorways_in_[cell]) {
    const Doorway& door = plan_.doorways[k];
    const float dx = std::abs(x - door.x);
    const float dz = std::abs(z - door.z);
    const float along = door.along_x ? dx : dz;
    const float across = door.along_x ? dz : dx;
    if (along <= door.reach && across <= door.half - room &&
        door.sill <= height + kKnee && door.top >= height + kHead) {
      return door.top;
    }
  }
  return std::nullopt;
}

std::optional<Room> Storeys::RoomAt(int storey, float level, float x, float z,
                                    float ground, bool swims) const {
  // A level at a ceiling is off by the rounding of its height.
  constexpr float kHair = 0.005f;
  Heights heights = At(x, z, swims);
  if (!std::isnan(heights[-kLowest])) {
    heights[-kLowest] = ground;
  }
  std::optional<Room> found;
  float ceiling = std::numeric_limits<float>::infinity();
  for (int k = 0; k < kMost; ++k) {
    if (std::isnan(heights[k])) {
      continue;
    }
    if (heights[k] <= level + (k + kLowest == storey ? kStep : kLip)) {
      if (!found || heights[k] > found->rest) {
        found = Room{
            .storey = k + kLowest, .rest = heights[k], .under = heights[k]};
      }
    } else {
      ceiling = std::min(ceiling, heights[k] - kSlab);
    }
  }
  if (!found) {
    return std::nullopt;
  }
  Room room = *found;
  const int cell = CellOf(x, z);
  const Obstacle* carrier = nullptr;
  bool walled = false;
  // Underside of the solids overhead, which a body on the floor fits under too.
  float overhead = std::numeric_limits<float>::infinity();
  for (const uint16_t k : solids_in_[cell]) {
    const Obstacle& solid = plan_.solids[k];
    if (solid.high <= room.rest + kKnee || solid.Away(x, z) >= kBody) {
      continue;
    }
    if (solid.high <= level + kLip) {
      if (solid.high > room.under) {
        room.under = solid.high;
        carrier = &solid;
      }
    } else if (solid.low >= level + kHead - kHair) {
      overhead = std::min(overhead, solid.low);
    } else if (solid.whole) {
      return std::nullopt;
    } else {
      walled = true;
    }
  }
  if (overhead < room.under + kHead) {
    return std::nullopt;
  }
  ceiling = std::min(ceiling, overhead);
  if (walled) {
    const std::optional<float> top =
        Through(x, z, std::max(level - kHair, room.rest), kBody);
    if (!top) {
      return std::nullopt;
    }
    ceiling = std::min(ceiling, *top);
  }
  // A roof carries nobody.
  for (const uint16_t k : covers_in_[cell]) {
    const std::optional<float> roof = plan_.covers[k].Height(x, z);
    if (!roof || *roof <= room.rest) {
      continue;
    }
    if (*roof <= level) {
      return std::nullopt;
    }
    ceiling = std::min(ceiling, *roof);
  }
  room.over = std::max(ceiling - kHead, room.under);
  if (level > room.over + kLip) {
    return std::nullopt;
  }
  if (carrier != nullptr && carrier->Away(x, z) > kPerch) {
    constexpr float kNearby = 0.01f;
    const float dx =
        carrier->Away(x + kNearby, z) - carrier->Away(x - kNearby, z);
    const float dz =
        carrier->Away(x, z + kNearby) - carrier->Away(x, z - kNearby);
    if (const float length = Length(dx, dz); length > 0.0f) {
      room.off_x = dx / length;
      room.off_z = dz / length;
    }
  }
  return room;
}

bool Storeys::Blocked(float x, float z, float height) const {
  const int cell = CellOf(x, z);
  if (cell < 0) {
    return false;
  }
  bool walled = false;
  for (const uint16_t k : solids_in_[cell]) {
    const Obstacle& solid = plan_.solids[k];
    if (solid.low >= height + kHead || solid.high <= height + kKnee ||
        solid.Away(x, z) >= kBody) {
      continue;
    }
    if (solid.whole) {
      return true;
    }
    walled = true;
  }
  return walled && !Through(x, z, height, kBody).has_value();
}

bool Storeys::Inside(float x, float y, float z, float room) const {
  const int cell = CellOf(x, z);
  if (cell < 0) {
    return false;
  }
  const bool walled = std::ranges::any_of(solids_in_[cell], [&](uint16_t k) {
    const Obstacle& solid = plan_.solids[k];
    return !solid.open && solid.low < y + room && solid.high > y - room &&
           solid.Away(x, z) <= room;
  });
  return walled && std::ranges::none_of(doorways_in_[cell], [&](uint16_t k) {
           const Doorway& door = plan_.doorways[k];
           const float dx = std::abs(x - door.x);
           const float dz = std::abs(z - door.z);
           return (door.along_x ? dx : dz) <= door.reach &&
                  (door.along_x ? dz : dx) <= door.half - room &&
                  door.sill <= y && door.top >= y + room;
         });
}

bool Storeys::Crosses(const std::array<float, 3>& from,
                      const std::array<float, 3>& to) const {
  const Heights before = At(from[0], from[2]);
  const Heights after = At(to[0], to[2]);
  for (int k = 0; k < kMost; ++k) {
    if (k == -kLowest || std::isnan(before[k]) || std::isnan(after[k])) {
      continue;
    }
    // Crosses the floor or ends inside its slab.
    const float was = from[1] - before[k];
    const float is = to[1] - after[k];
    if ((was > 0.0f) != (is > 0.0f) || (is <= 0.0f && is > -kSlab)) {
      return true;
    }
  }
  const int cell = CellOf(to[0], to[2]);
  if (cell < 0) {
    return false;
  }
  return std::ranges::any_of(covers_in_[cell], [&](uint16_t k) {
    const Cover& cover = plan_.covers[k];
    const std::optional<float> was = cover.Height(from[0], from[2]);
    const std::optional<float> is = cover.Height(to[0], to[2]);
    if (!is) {
      return false;
    }
    // Enters over the edge of the roof. Blocked within the slab.
    if (!was) {
      return to[1] > cover.eaves - kSlab && to[1] < *is + kSlab;
    }
    return (from[1] > *was) != (to[1] > *is);
  });
}

float Storeys::Clear(const std::array<float, 3>& from,
                     const std::array<float, 3>& to, float room) const {
  const float dx = to[0] - from[0];
  const float dy = to[1] - from[1];
  const float dz = to[2] - from[2];
  const float length = std::sqrt(dx * dx + dy * dy + dz * dz);
  const int steps = static_cast<int>(std::ceil(length / kStride));
  std::array<float, 3> at = from;
  for (int step = 1; step <= steps; ++step) {
    const float share = static_cast<float>(step) / static_cast<float>(steps);
    const std::array<float, 3> next = {
        from[0] + dx * share, from[1] + dy * share, from[2] + dz * share};
    if ((bounds_.Has(next[0], next[2]) || bounds_.Has(at[0], at[2])) &&
        (Inside(next[0], next[1], next[2], room) || Crosses(at, next))) {
      return static_cast<float>(step - 1) / static_cast<float>(steps);
    }
    at = next;
  }
  return 1.0f;
}

std::optional<float> Storeys::Top(float x, float z) const {
  const int cell = CellOf(x, z);
  if (cell < 0) {
    return std::nullopt;
  }
  std::optional<float> top;
  const Heights heights = At(x, z);
  for (int k = -kLowest + 1; k < kMost; ++k) {
    if (!std::isnan(heights[k])) {
      top = std::max(top.value_or(heights[k]), heights[k]);
    }
  }
  for (const uint16_t k : covers_in_[cell]) {
    if (const std::optional<float> cover = plan_.covers[k].Height(x, z)) {
      top = std::max(top.value_or(*cover), *cover);
    }
  }
  return top;
}

Storeys::Bounds Storeys::BoundsOf(int storey) const {
  constexpr float kFar = std::numeric_limits<float>::max();
  Bounds bounds{kFar, kFar, -kFar, -kFar};
  for (const Floor& floor : plan_.floors) {
    if (floor.storey == storey && !floor.hole) {
      const Box box = BoxOf(floor);
      bounds.x0 = std::min(bounds.x0, box.x0);
      bounds.z0 = std::min(bounds.z0, box.z0);
      bounds.x1 = std::max(bounds.x1, box.x1);
      bounds.z1 = std::max(bounds.z1, box.z1);
    }
  }
  return bounds.x0 > bounds.x1 ? Bounds{} : bounds;
}

}  // namespace nanommo
