#include "common/content/seats.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <set>
#include <utility>
#include <vector>

#include "common/content/buildings.h"
#include "common/content/castle.h"
#include "common/content/castle.pb.h"

namespace nanommo {

namespace {

// Meters of a bench per player.
constexpr float kSeatRoom = 0.72f;

// Meters from the edge of a bench to a table that it belongs to.
constexpr float kAtTable = 0.7f;

// Meters over the floor of a throne's cushion, and from the seat to the edge.
constexpr float kCushion = 0.5f;
constexpr float kToEdge = 0.3f;

constexpr float kDegree = std::numbers::pi_v<float> / 180.0f;

float YawTo(Place way) { return std::atan2(way.x, way.z); }

Place Ahead(Place from, Place way, float meters) {
  return {.x = from.x + way.x * meters, .z = from.z + way.z * meters};
}

int SeatsAlong(float length) {
  return std::max(static_cast<int>(length / kSeatRoom), 1);
}

// Meters from the middle of a bench to the k-th seat on it.
float Along(int k, int seats) {
  return (static_cast<float>(k) - static_cast<float>(seats - 1) / 2.0f) *
         kSeatRoom;
}

class SeatList {
 public:
  std::vector<Seat> Take() { return std::move(seats_); }

  void AddBuilding(const world::Building& building) {
    const world::Building filled = Filled(building);
    const float turn = filled.facing() * kDegree;
    const Place ahead{.x = std::sin(turn), .z = -std::cos(turn)};
    const Place middle{.x = filled.x(), .z = filled.z()};
    if (filled.has_prop() && filled.prop().kind() == world::Prop::BENCH) {
      const int seats = SeatsAlong(2.0f * PropReach(filled.prop()).x);
      for (int k = 0; k < seats; ++k) {
        Add({.at =
                 Ahead(middle, {.x = -ahead.z, .z = ahead.x}, Along(k, seats)),
             .height = PropTop(filled.prop()),
             .yaw = YawTo(ahead)});
      }
    }
    if (filled.has_automaton() && filled.automaton().has_chair()) {
      const world::Chair& chair = filled.automaton().chair();
      Add({.kind = Seat::Kind::kChair,
           .seated = skills::Emote::TABLE,
           .at = Ahead(middle, ahead, chair.ahead()),
           .height = chair.height(),
           .yaw = YawTo({.x = -ahead.x, .z = -ahead.z})});
    }
  }

  void AddFitting(const CastleFitting& fitting,
                  const std::vector<CastleFitting>& around) {
    const Place middle{.x = fitting.x, .z = fitting.z};
    const Place ahead = WayOf(fitting.facing);
    if (fitting.kind == castle::Fitting::THRONE) {
      Add({.kind = Seat::Kind::kThrone,
           .seated = skills::Emote::ARMS,
           .at = Ahead(middle, ahead, fitting.depth / 2.0f - kToEdge),
           .storey = fitting.storey,
           .height = kCushion,
           .yaw = YawTo(ahead)});
    }
    if (fitting.kind != castle::Fitting::BENCH) {
      return;
    }
    // The length is the depth of the fitting, and the sides are the long ones.
    const Place side{.x = -ahead.z, .z = ahead.x};
    const Place other{.x = ahead.z, .z = -ahead.x};
    const bool here = TableBeside(fitting, side, around);
    const bool there = TableBeside(fitting, other, around);
    const int seats = SeatsAlong(fitting.depth);
    for (int k = 0; k < seats; ++k) {
      Add({.seated =
               here || there ? skills::Emote::TABLE : skills::Emote::BENCH,
           .at = Ahead(middle, ahead, Along(k, seats)),
           .storey = fitting.storey,
           .height = fitting.height,
           .yaw = YawTo(here ? side : other),
           .both = here == there});
    }
  }

 private:
  static bool TableBeside(const CastleFitting& bench, Place side,
                          const std::vector<CastleFitting>& around) {
    const float x = bench.x + side.x * (bench.width / 2.0f + kAtTable);
    const float z = bench.z + side.z * (bench.width / 2.0f + kAtTable);
    return std::ranges::any_of(around, [&](const CastleFitting& table) {
      if ((table.kind != castle::Fitting::TABLE &&
           table.kind != castle::Fitting::DESK) ||
          table.storey != bench.storey) {
        return false;
      }
      const Place way = WayOf(table.facing);
      const bool turned = way.x != 0.0f;
      const float half_x = (turned ? table.depth : table.width) / 2.0f;
      const float half_z = (turned ? table.width : table.depth) / 2.0f;
      return std::abs(x - table.x) < half_x && std::abs(z - table.z) < half_z;
    });
  }

  void Add(Seat seat) {
    seat.id = static_cast<uint32_t>(seats_.size()) + 1;
    seats_.push_back(seat);
  }

  std::vector<Seat> seats_;
};

}  // namespace

std::vector<Seat> SeatsOf(const world::Land& land) {
  SeatList seats;
  for (const world::Building& building : land.town().buildings()) {
    seats.AddBuilding(building);
  }
  if (land.has_castle()) {
    const CastlePlan plan = PlanOf(land.castle());
    for (const CastleFitting& fitting : plan.fittings) {
      seats.AddFitting(fitting, plan.fittings);
    }
  }
  return seats.Take();
}

const Seat* NearestSeat(const std::vector<Seat>& seats, Place from, int storey,
                        float reach, const std::set<uint32_t>& taken) {
  const Seat* nearest = nullptr;
  float least = reach;
  for (const Seat& seat : seats) {
    const float away = std::hypot(seat.at.x - from.x, seat.at.z - from.z);
    if (seat.storey == storey && away <= least && !taken.contains(seat.id)) {
      least = away;
      nearest = &seat;
    }
  }
  return nearest;
}

uint32_t SeatAt(const std::vector<Seat>& seats, Place at, int storey) {
  const Seat* seat = NearestSeat(seats, at, storey, kSeatRoom / 2.0f);
  return seat != nullptr ? seat->id : 0;
}

float YawOn(const Seat& seat, Place from) {
  const float dx = from.x - seat.at.x;
  const float dz = from.z - seat.at.z;
  const bool behind = std::sin(seat.yaw) * dx + std::cos(seat.yaw) * dz < 0.0f;
  return seat.both && behind ? seat.yaw + std::numbers::pi_v<float> : seat.yaw;
}

}  // namespace nanommo
