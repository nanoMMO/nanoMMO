#include "server/world/bodies.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include "server/world/air.h"

namespace nanommo {

namespace {

// Radians.
constexpr float kMostTurn = 50.0f * std::numbers::pi_v<float> / 180.0f;
constexpr float kQuarter = std::numbers::pi_v<float> / 2.0f;

// Radians, by which two at one place turn past the side of each other.
constexpr float kPartsBy = 40.0f * std::numbers::pi_v<float> / 180.0f;

// Share of the room over which a turn grows to all of it.
constexpr float kEases = 0.4f;

// Rooms ahead at which a turn starts. At a run, 0.3 s before the other.
constexpr float kLooksAhead = 2.0f;

// How fast the room shrinks with the overlap around a body, and the smallest
// share.
constexpr float kShrinks = 0.4f;
constexpr float kLeast = 0.85f;

// Share of the way that a fighter moves for one who has stood for less time.
constexpr float kFighterGives = 0.35f;

// Meters. Bodies this close to their room stay where they are.
constexpr float kNear = 0.02f;

// Meters. Closer bodies part by their ids.
constexpr float kSamePlace = 0.01f;

// Meters between two heights above the ground.
constexpr float kOver = 1.0f;

struct CellAt {
  int x = 0;
  int z = 0;
  auto operator<=>(const CellAt&) const = default;
};

CellAt CellIn(Position at, float cell) {
  return {.x = static_cast<int>(std::floor(at.x.metres() / cell)),
          .z = static_cast<int>(std::floor(at.z.metres() / cell))};
}

// Of the way between two, by the one who asks.
float ShareOf(const Body& body, const Body& other) {
  if (body.stood == other.stood) {
    return 0.5f;
  }
  const bool stays = body.stood > other.stood;
  const float gives = (stays ? body : other).fights ? kFighterGives : 0.0f;
  return stays ? gives : 1.0f - gives;
}

// The golden angle keeps the ways of neighboring ids apart.
Place WayOf(uint32_t id) {
  const float angle = 2.3999632f * static_cast<float>(id % 1024);
  return {.x = std::sin(angle), .z = std::cos(angle)};
}

}  // namespace

void Bodies::Fill(std::vector<Body> bodies) {
  bodies_ = std::move(bodies);
  float room = kRoomOnFoot;
  for (const Body& body : bodies_) {
    room = std::max(room, body.room);
  }
  cell_ = kLooksAhead * room;
  std::ranges::sort(bodies_, {}, [this](const Body& body) {
    return std::pair(CellIn(body.at, cell_), body.id);
  });
}

Bodies::Others Bodies::Around(const Body& body) const {
  Others others;
  const CellAt cell = CellIn(body.at, cell_);
  const auto cell_of = [this](const Body& other) {
    return CellIn(other.at, cell_);
  };
  for (int x = cell.x - 1; x <= cell.x + 1; ++x) {
    const auto from = std::ranges::lower_bound(
        bodies_, CellAt{.x = x, .z = cell.z - 1}, {}, cell_of);
    for (auto other = from; other != bodies_.end() &&
                            cell_of(*other) <= CellAt{.x = x, .z = cell.z + 1};
         ++other) {
      if (other->id == body.id || other->at.storey != body.at.storey ||
          std::abs(other->at.height - body.at.height) > kOver) {
        continue;
      }
      Beside beside{.body = &*other,
                    .x = other->at.x - body.at.x,
                    .z = other->at.z - body.at.z,
                    .room = (other->room + body.room) / 2.0f};
      beside.apart = std::hypot(beside.x, beside.z);
      if (beside.apart < kLooksAhead * beside.room) {
        others.overlap += std::max(1.0f - beside.apart / beside.room, 0.0f);
        others.beside.push_back(beside);
      }
    }
  }
  for (Beside& beside : others.beside) {
    beside.room *= std::max(1.0f / (1.0f + kShrinks * others.overlap), kLeast);
  }
  return others;
}

Place Bodies::Past(const Body& body, Place direction) const {
  const float length = std::hypot(direction.x, direction.z);
  if (length == 0.0f || bodies_.empty()) {
    return direction;
  }
  const Place ahead{.x = direction.x / length, .z = direction.z / length};
  const Place right{.x = -ahead.z, .z = ahead.x};
  const Others others = Around(body);
  float turn = 0.0f;
  for (const Beside& beside : others.beside) {
    const float before = beside.x * ahead.x + beside.z * ahead.z;
    const float side = beside.x * right.x + beside.z * right.z;
    // The room of those ahead is longer.
    const float near =
        std::hypot(before > 0.0f ? before / kLooksAhead : before, side) /
        beside.room;
    if (near >= 1.0f) {
      continue;
    }
    float to_right = side > kSamePlace ? -1.0f : 1.0f;
    float off = std::atan2(std::abs(side), before);
    if (beside.apart < kSamePlace) {
      to_right = body.id < beside.body->id ? 1.0f : -1.0f;
      off = 0.0f;
    }
    // Along the edge of the room, and away from the middle inside of it.
    const float clear =
        beside.apart > beside.room
            ? std::asin(beside.room / beside.apart)
            : kQuarter + kPartsBy * (1.0f - beside.apart / beside.room);
    turn += to_right * std::max(clear - off, 0.0f) *
            std::min((1.0f - near) / kEases, 1.0f);
  }
  turn = std::clamp(turn / (1.0f + others.overlap), -kMostTurn, kMostTurn);
  const float along = length * std::cos(turn);
  const float across = length * std::sin(turn);
  return {.x = along * ahead.x + across * right.x,
          .z = along * ahead.z + across * right.z};
}

Place Bodies::Aside(const Body& body) const {
  Place way;
  if (bodies_.empty()) {
    return way;
  }
  for (const Beside& beside : Around(body).beside) {
    const float overlap = beside.room - beside.apart;
    const float share = ShareOf(body, *beside.body);
    if (overlap < kNear || share == 0.0f) {
      continue;
    }
    Place off;
    if (beside.apart < kSamePlace) {
      off = WayOf(body.id);
    } else {
      off = {.x = -beside.x / beside.apart, .z = -beside.z / beside.apart};
    }
    way.x += share * overlap * off.x;
    way.z += share * overlap * off.z;
  }
  return way;
}

Place OutOf(std::span<const LargeBody> large, const Body& body) {
  Place way;
  for (const LargeBody& other : large) {
    const float x = body.at.x - other.at.x;
    const float z = body.at.z - other.at.z;
    const float apart = std::hypot(x, z);
    const float inside = other.girth - apart;
    if (inside < kNear || other.at.storey != body.at.storey ||
        std::abs(other.at.height - body.at.height) > kOver) {
      continue;
    }
    const Place off = apart < kSamePlace
                          ? WayOf(body.id)
                          : Place{.x = x / apart, .z = z / apart};
    way.x += inside * off.x;
    way.z += inside * off.z;
  }
  return way;
}

void PassOthers(const Bodies& others, const Body& body, const Air& air,
                Keys& keys) {
  if (Aloft(body.at, air) || air.dash.left > 0.0f) {
    return;
  }
  const Place way = others.Past(body, {.x = keys.x, .z = keys.z});
  keys.x = way.x;
  keys.z = way.z;
}

}  // namespace nanommo
