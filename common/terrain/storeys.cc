#include "common/terrain/storeys.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "absl/log/check.h"

namespace nanommo {

namespace {

// Meters.
constexpr float kCell = 4.0f;
constexpr float kMargin = 0.6f;
constexpr float kStride = 0.1f;

constexpr float kNone = std::numeric_limits<float>::quiet_NaN();
constexpr float kFar = std::numeric_limits<float>::max();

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
  if (floor.field != nullptr) {
    const HeightField& field = *floor.field;
    return {field.x0, field.z0, field.x1(), field.z1()};
  }
  if (floor.round) {
    return {floor.middle_x - floor.outer, floor.middle_z - floor.outer,
            floor.middle_x + floor.outer, floor.middle_z + floor.outer};
  }
  if (!floor.outline.empty()) {
    Box box{kFar, kFar, -kFar, -kFar};
    for (const auto& [x, z] : floor.outline) {
      box = {std::min(box.x0, x), std::min(box.z0, z), std::max(box.x1, x),
             std::max(box.z1, z)};
    }
    return box;
  }
  return {floor.x0, floor.z0, floor.x1, floor.z1};
}

Box BoxOf(const Obstacle& solid) {
  const float across = std::abs(solid.along[0]);
  const float down = std::abs(solid.along[1]);
  const float half_x =
      solid.round ? solid.outer : across * solid.half_x + down * solid.half_z;
  const float half_z =
      solid.round ? solid.outer : down * solid.half_x + across * solid.half_z;
  return {solid.x - half_x, solid.z - half_z, solid.x + half_x,
          solid.z + half_z};
}

Box BoxOf(const Doorway& door) {
  const float half_x = door.along_x ? door.reach : door.half;
  const float half_z = door.along_x ? door.half : door.reach;
  return {door.x - half_x, door.z - half_z, door.x + half_x, door.z + half_z};
}

Box BoxOf(const Cover& cover) {
  const float across = std::abs(cover.along[0]);
  const float down = std::abs(cover.along[1]);
  const float half_x = across * cover.half_x + down * cover.half_z;
  const float half_z = down * cover.half_x + across * cover.half_z;
  return {cover.x - half_x, cover.z - half_z, cover.x + half_x,
          cover.z + half_z};
}

}  // namespace

void Move(StoreyPlan& plan, float x, float z) {
  const auto move = [x, z](float& at_x, float& at_z) {
    at_x += x;
    at_z += z;
  };
  for (Floor& floor : plan.floors) {
    move(floor.x0, floor.z0);
    move(floor.x1, floor.z1);
    move(floor.middle_x, floor.middle_z);
    for (auto& [at_x, at_z] : floor.outline) {
      move(at_x, at_z);
    }
    if (floor.field != nullptr) {
      HeightField field = *floor.field;
      move(field.x0, field.z0);
      floor.field = std::make_shared<const HeightField>(std::move(field));
    }
  }
  for (Obstacle& solid : plan.solids) {
    move(solid.x, solid.z);
  }
  for (Doorway& doorway : plan.doorways) {
    move(doorway.x, doorway.z);
  }
  for (Cover& cover : plan.covers) {
    move(cover.x, cover.z);
  }
  for (auto& [at_x, at_z] : plan.ways_in) {
    move(at_x, at_z);
  }
  if (plan.lattice) {
    move(plan.lattice->x, plan.lattice->z);
  }
}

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
  if (field != nullptr) {
    return field->Has(x, z);
  }
  if (!outline.empty()) {
    // Even-odd rule.
    bool inside = false;
    for (std::size_t k = 0, last = outline.size() - 1; k < outline.size();
         last = k++) {
      const auto& [ax, az] = outline[k];
      const auto& [bx, bz] = outline[last];
      if ((az > z) != (bz > z) && x < ax + (bx - ax) * (z - az) / (bz - az)) {
        inside = !inside;
      }
    }
    return inside;
  }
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
  if (field != nullptr) {
    return field->Height(x, z);
  }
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
    case Rise::kAlong: {
      const float dx = x1 - x0;
      const float dz = z1 - z0;
      share = ((x - x0) * dx + (z - z0) * dz) / (dx * dx + dz * dz);
      const std::size_t last = profile.size() - 1;
      const float at = std::clamp(share, 0.0f, 1.0f) * static_cast<float>(last);
      const std::size_t k = std::min(static_cast<std::size_t>(at), last - 1);
      return profile[k] +
             (profile[k + 1] - profile[k]) * (at - static_cast<float>(k));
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
  const float ahead = dx * along[0] + dz * along[1];
  const float aside = dz * along[0] - dx * along[1];
  return Length(std::max(std::abs(ahead) - half_x, 0.0f),
                std::max(std::abs(aside) - half_z, 0.0f));
}

std::optional<float> Cover::Height(float at_x, float at_z) const {
  const float dx = at_x - x;
  const float dz = at_z - z;
  const float across = std::abs(dx * along[0] + dz * along[1]) / half_x;
  const float down = std::abs(dz * along[0] - dx * along[1]) / half_z;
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

std::pair<float, float> Cover::Down(float at_x, float at_z) const {
  constexpr float kNearby = 0.01f;
  const float here = Height(at_x, at_z).value_or(eaves);
  const auto falls = [&](float dx, float dz) {
    return Height(at_x - dx, at_z - dz).value_or(here) -
           Height(at_x + dx, at_z + dz).value_or(here);
  };
  float dx = falls(kNearby, 0.0f);
  float dz = falls(0.0f, kNearby);
  // Level, or on the ridge.
  if (Length(dx, dz) < 0.1f * kNearby) {
    dx = at_x - x;
    dz = at_z - z;
  }
  const float length = Length(dx, dz);
  return length > 0.0f ? std::pair(dx / length, dz / length)
                       : std::pair(1.0f, 0.0f);
}

Storeys::Site::Site(StoreyPlan plan) : plan_(std::move(plan)) {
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
    CHECK(floor.rise != Floor::Rise::kAlong || floor.profile.size() > 1)
        << "a rise along a floor goes from one height to another";
    grow(BoxOf(floor));
    if (!floor.hole) {
      storeys.insert(floor.storey);
    }
  }
  for (const Obstacle& solid : plan_.solids) {
    grow(BoxOf(solid));
  }
  // Paths start at a way in, on the squares within the bounds.
  for (const auto& [x, z] : plan_.ways_in) {
    grow({x, z, x, z});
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

int Storeys::Site::CellOf(float x, float z) const {
  if (!bounds_.Has(x, z)) {
    return -1;
  }
  return static_cast<int>((z - bounds_.z0) / kCell) * across_ +
         static_cast<int>((x - bounds_.x0) / kCell);
}

Storeys::Storeys(std::vector<StoreyPlan> plans) {
  sites_.reserve(plans.size());
  std::vector<Bounds> bounds;
  bounds.reserve(plans.size());
  std::set<int> storeys;
  for (StoreyPlan& plan : plans) {
    const Site& site = sites_.emplace_back(std::move(plan));
    bounds.push_back(site.bounds());
    storeys.insert(site.storeys().begin(), site.storeys().end());
  }
  grid_ = BoxGrid(bounds);
  storeys_.assign(storeys.begin(), storeys.end());
}

Storeys Storeys::Opened(int stages) const {
  Storeys opened = *this;
  for (Site& site : opened.sites_) {
    site.stages_ = stages;
  }
  return opened;
}

bool Storeys::Has(float x, float z) const {
  return std::ranges::any_of(SitesBy(x, z), [x, z](const Site& site) {
    return site.bounds_.Has(x, z);
  });
}

bool Storeys::Near(float from_x, float from_z, float to_x, float to_z,
                   float room) const {
  return std::ranges::any_of(sites_, [&](const Site& site) {
    const Bounds& in = site.bounds_;
    return std::min(from_x, to_x) <= in.x1 + room &&
           std::max(from_x, to_x) >= in.x0 - room &&
           std::min(from_z, to_z) <= in.z1 + room &&
           std::max(from_z, to_z) >= in.z0 - room;
  });
}

Storeys::Heights Storeys::At(float x, float z, bool swims, bool cut) const {
  Heights heights;
  heights.fill(kNone);
  heights[-kLowest] = 0.0f;
  for (const Site& site : SitesBy(x, z)) {
    const int cell = site.CellOf(x, z);
    if (cell < 0 || (cut && site.plan_.cutaway)) {
      continue;
    }
    for (const uint16_t k : site.floors_in_[cell]) {
      const Floor& floor = site.plan_.floors[k];
      if (floor.Has(x, z) && !(swims && floor.spans)) {
        heights[floor.storey - kLowest] =
            floor.hole ? kNone : floor.Height(x, z);
      }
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

const Doorway* Storeys::Site::Through(int cell, float x, float z, float height,
                                      float room) const {
  for (const uint16_t k : doorways_in_[cell]) {
    const Doorway& door = plan_.doorways[k];
    if (door.after > stages_) {
      continue;
    }
    const float dx = std::abs(x - door.x);
    const float dz = std::abs(z - door.z);
    const float along = door.along_x ? dx : dz;
    const float across = door.along_x ? dz : dx;
    if (along <= door.reach && across <= door.half - room &&
        door.sill <= height + kKnee && door.top >= height + kHead) {
      return &door;
    }
  }
  return nullptr;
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
  const Obstacle* carrier = nullptr;
  const Cover* roof = nullptr;
  // Underside of the solids overhead, which a body on the floor fits under too.
  float overhead = std::numeric_limits<float>::infinity();
  for (const Site& site : SitesBy(x, z)) {
    const int cell = site.CellOf(x, z);
    if (cell < 0) {
      continue;
    }
    bool walled = false;
    for (const uint16_t k : site.solids_in_[cell]) {
      const Obstacle& solid = site.plan_.solids[k];
      if (solid.high <= room.rest + kKnee || solid.Away(x, z) >= kBody) {
        continue;
      }
      if (solid.high <= level + kLip) {
        if (solid.high > room.under) {
          room.under = solid.high;
          carrier = &solid;
          roof = nullptr;
        }
      } else if (solid.low >= level + kHead - kHair) {
        overhead = std::min(overhead, solid.low);
      } else if (solid.whole) {
        return std::nullopt;
      } else {
        walled = true;
      }
    }
    if (walled) {
      const Doorway* door =
          site.Through(cell, x, z, std::max(level - kHair, room.rest), kBody);
      if (door == nullptr) {
        return std::nullopt;
      }
      ceiling = std::min(ceiling, door->top);
      // The wall under a doorway at the head of a stair.
      if (door->sill > room.rest + kKnee) {
        if (door->sill > level + kLip) {
          return std::nullopt;
        }
        if (door->sill > room.under) {
          room.under = door->sill;
          carrier = nullptr;
          roof = nullptr;
        }
      }
    }
    for (const uint16_t k : site.covers_in_[cell]) {
      const Cover& cover = site.plan_.covers[k];
      const std::optional<float> height = cover.Height(x, z);
      if (!height || *height <= room.under) {
        continue;
      }
      if (*height <= level + kLip) {
        room.under = *height;
        roof = &cover;
      } else {
        ceiling = std::min(ceiling, *height);
      }
    }
  }
  if (overhead < room.under + kHead) {
    return std::nullopt;
  }
  ceiling = std::min(ceiling, overhead);
  room.over = std::max(ceiling - kHead, room.under);
  if (level > room.over + kLip) {
    return std::nullopt;
  }
  if (roof != nullptr) {
    room.carries = false;
    std::tie(room.off_x, room.off_z) = roof->Down(x, z);
    return room;
  }
  if (carrier == nullptr) {
    return room;
  }
  room.carries = carrier->carries;
  if (!room.carries || carrier->Away(x, z) > kPerch) {
    constexpr float kNearby = 0.01f;
    float dx = carrier->Away(x + kNearby, z) - carrier->Away(x - kNearby, z);
    float dz = carrier->Away(x, z + kNearby) - carrier->Away(x, z - kNearby);
    if (dx == 0.0f && dz == 0.0f) {
      dx = x - carrier->x;
      dz = z - carrier->z;
    }
    if (const float length = Length(dx, dz); length > 0.0f) {
      room.off_x = dx / length;
      room.off_z = dz / length;
    }
  }
  return room;
}

bool Storeys::Blocked(float x, float z, float height) const {
  for (const Site& site : SitesBy(x, z)) {
    const int cell = site.CellOf(x, z);
    if (cell < 0) {
      continue;
    }
    bool walled = false;
    for (const uint16_t k : site.solids_in_[cell]) {
      const Obstacle& solid = site.plan_.solids[k];
      if (solid.low >= height + kHead || solid.high <= height + kKnee ||
          solid.Away(x, z) >= kBody) {
        continue;
      }
      if (solid.whole) {
        return true;
      }
      walled = true;
    }
    if (walled && site.Through(cell, x, z, height, kBody) == nullptr) {
      return true;
    }
  }
  return false;
}

bool Storeys::Inside(float x, float y, float z, float room, bool cut) const {
  return std::ranges::any_of(SitesBy(x, z), [&](const Site& site) {
    const int cell = site.CellOf(x, z);
    if (cell < 0 || (cut && site.plan_.cutaway)) {
      return false;
    }
    const StoreyPlan& plan = site.plan_;
    const bool walled =
        std::ranges::any_of(site.solids_in_[cell], [&](uint16_t k) {
          const Obstacle& solid = plan.solids[k];
          return !solid.open && solid.low < y + room && solid.high > y - room &&
                 solid.Away(x, z) <= room;
        });
    return walled &&
           std::ranges::none_of(site.doorways_in_[cell], [&](uint16_t k) {
             const Doorway& door = plan.doorways[k];
             const float dx = std::abs(x - door.x);
             const float dz = std::abs(z - door.z);
             return door.after <= site.stages_ &&
                    (door.along_x ? dx : dz) <= door.reach &&
                    (door.along_x ? dz : dx) <= door.half - room &&
                    door.sill <= y && door.top >= y + room;
           });
  });
}

bool Storeys::Crosses(const std::array<float, 3>& from,
                      const std::array<float, 3>& to, bool cut) const {
  const Heights before = At(from[0], from[2], false, cut);
  const Heights after = At(to[0], to[2], false, cut);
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
  return std::ranges::any_of(SitesBy(to[0], to[2]), [&](const Site& site) {
    const int cell = site.CellOf(to[0], to[2]);
    return cell >= 0 && !(cut && site.plan_.cutaway) &&
           std::ranges::any_of(site.covers_in_[cell], [&](uint16_t k) {
             const Cover& cover = site.plan_.covers[k];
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
  });
}

float Storeys::Clear(const std::array<float, 3>& from,
                     const std::array<float, 3>& to, float room,
                     bool cut) const {
  if (!Near(from[0], from[2], to[0], to[2], 0.0f)) {
    return 1.0f;
  }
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
    if ((Has(next[0], next[2]) || Has(at[0], at[2])) &&
        (Inside(next[0], next[1], next[2], room, cut) ||
         Crosses(at, next, cut))) {
      return static_cast<float>(step - 1) / static_cast<float>(steps);
    }
    at = next;
  }
  return 1.0f;
}

std::optional<float> Storeys::Top(float x, float z, float from) const {
  if (!Has(x, z)) {
    return std::nullopt;
  }
  std::optional<float> top;
  const auto rise = [&](float height) {
    if (height <= from + kShelter) {
      top = std::max(top.value_or(height), height);
    }
  };
  const Heights heights = At(x, z);
  for (int k = -kLowest + 1; k < kMost; ++k) {
    if (!std::isnan(heights[k])) {
      rise(heights[k]);
    }
  }
  for (const Site& site : SitesBy(x, z)) {
    const int cell = site.CellOf(x, z);
    if (cell < 0) {
      continue;
    }
    for (const uint16_t k : site.covers_in_[cell]) {
      if (const std::optional<float> cover =
              site.plan_.covers[k].Height(x, z)) {
        rise(*cover);
      }
    }
  }
  return top;
}

Storeys::Bounds Storeys::Site::BoundsOf(int storey) const {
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
