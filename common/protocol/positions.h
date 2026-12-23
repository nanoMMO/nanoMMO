#ifndef NANOMMO_COMMON_PROTOCOL_POSITIONS_H_
#define NANOMMO_COMMON_PROTOCOL_POSITIONS_H_

#include <algorithm>
#include <cstdint>
#include <limits>

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"

namespace nanommo {

// Protocol positions are in centimeters, Coordinate stores millimeters.

constexpr float Metres(int32_t centimetres) {
  return static_cast<float>(static_cast<double>(centimetres) / 100.0);
}

inline protocol::Position ToProtocol(Position at) {
  protocol::Position sent;
  sent.set_x_cm(at.x.centimetres());
  sent.set_z_cm(at.z.centimetres());
  sent.set_storey(at.storey);
  return sent;
}

inline Position FromProtocol(const protocol::Position& sent) {
  return {.x = Coordinate::FromCentimetres(sent.x_cm()),
          .z = Coordinate::FromCentimetres(sent.z_cm()),
          .storey = sent.storey()};
}

/// Players alone have one.
template <typename Unit>
int32_t HeightIn(const Unit& unit) {
  if constexpr (requires { unit.height_cm(); }) {
    return unit.height_cm();
  } else {
    return 0;
  }
}

/// For units from Parts::world(), relative to the land's center.
template <typename Unit>
Position PositionOf(const Unit& unit) {
  return {.x = Coordinate::FromCentimetres(unit.x_cm()),
          .z = Coordinate::FromCentimetres(unit.z_cm()),
          .storey = unit.storey(),
          .height = Coordinate::FromCentimetres(HeightIn(unit))};
}

/// Saturates at the limits of int32.
constexpr int32_t AddCentimetres(int32_t a, int32_t b) {
  return static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{a} + b, std::numeric_limits<int32_t>::min(),
                          std::numeric_limits<int32_t>::max()));
}

/// For units of a received snapshot, relative to World.origin.
template <typename Unit>
Position PositionIn(const protocol::World& world, const Unit& unit) {
  return {.x = Coordinate::FromCentimetres(
              AddCentimetres(world.origin().x_cm(), unit.x_cm())),
          .z = Coordinate::FromCentimetres(
              AddCentimetres(world.origin().z_cm(), unit.z_cm())),
          .storey = unit.storey(),
          .height = Coordinate::FromCentimetres(HeightIn(unit))};
}

template <typename Unit>
void Put(Unit& unit, Position at) {
  unit.set_x_cm(at.x.centimetres());
  unit.set_z_cm(at.z.centimetres());
  unit.set_storey(at.storey);
  if constexpr (requires { unit.height_cm(); }) {
    unit.set_height_cm(at.height.centimetres());
  }
}

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_POSITIONS_H_
