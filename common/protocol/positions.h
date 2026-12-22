#ifndef NANOMMO_COMMON_PROTOCOL_POSITIONS_H_
#define NANOMMO_COMMON_PROTOCOL_POSITIONS_H_

#include <algorithm>
#include <cstdint>
#include <limits>

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"

namespace nanommo {

// In centimeters here, millimeters on the server and meters in the client.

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

/// For a world from Parts, whose origin is the land's middle.
template <typename Unit>
Position PositionOf(const Unit& unit) {
  return {.x = Coordinate::FromCentimetres(unit.x_cm()),
          .z = Coordinate::FromCentimetres(unit.z_cm()),
          .storey = unit.storey()};
}

/// Held within 32 bits.
constexpr int32_t AddCentimetres(int32_t a, int32_t b) {
  return static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{a} + b, std::numeric_limits<int32_t>::min(),
                          std::numeric_limits<int32_t>::max()));
}

/// For a world as it came, with an origin of its own.
template <typename Unit>
Position PositionIn(const protocol::World& world, const Unit& unit) {
  return {.x = Coordinate::FromCentimetres(
              AddCentimetres(world.origin().x_cm(), unit.x_cm())),
          .z = Coordinate::FromCentimetres(
              AddCentimetres(world.origin().z_cm(), unit.z_cm())),
          .storey = unit.storey()};
}

template <typename Unit>
void Put(Unit& unit, Position at) {
  unit.set_x_cm(at.x.centimetres());
  unit.set_z_cm(at.z.centimetres());
  unit.set_storey(at.storey);
}

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_POSITIONS_H_
