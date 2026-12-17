#ifndef NANOMMO_COMMON_PROTOCOL_POSITIONS_H_
#define NANOMMO_COMMON_PROTOCOL_POSITIONS_H_

#include <algorithm>
#include <cstdint>
#include <limits>

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"

namespace nanommo {

// Places as the protocol has them, in whole centimetres, which are a unit's x_cm
// and z_cm from its world's origin and a Position from the land's middle. The
// server keeps them in whole millimetres, and the client draws in metres.

/// Whole centimetres in metres.
constexpr float Metres(int32_t centimetres) {
  return static_cast<float>(static_cast<double>(centimetres) / 100.0);
}

/// The place in a message, to the nearest centimetre.
inline protocol::Position ToProtocol(Position at) {
  protocol::Position sent;
  sent.set_x_cm(at.x.centimetres());
  sent.set_z_cm(at.z.centimetres());
  return sent;
}

inline Position FromProtocol(const protocol::Position& sent) {
  return {.x = Coordinate::FromCentimetres(sent.x_cm()),
          .z = Coordinate::FromCentimetres(sent.z_cm())};
}

/// Where a player, monster, NPC or ground item is, in a world whose origin is
/// the land's middle, as a world from Parts, or one a server's put together
/// before it's sent.
template <typename Unit>
Position PositionOf(const Unit& unit) {
  return {.x = Coordinate::FromCentimetres(unit.x_cm()),
          .z = Coordinate::FromCentimetres(unit.z_cm())};
}

/// The two in centimetres added, held within 32 bits.
constexpr int32_t AddCentimetres(int32_t a, int32_t b) {
  return static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{a} + b, std::numeric_limits<int32_t>::min(),
                          std::numeric_limits<int32_t>::max()));
}

/// Where a unit of a world as it came is, from the land's middle, which is
/// its place from the world's origin and the origin added together. Parts
/// does the same for the world it keeps.
template <typename Unit>
Position PositionIn(const protocol::World& world, const Unit& unit) {
  return {.x = Coordinate::FromCentimetres(
              AddCentimetres(world.origin().x_cm(), unit.x_cm())),
          .z = Coordinate::FromCentimetres(
              AddCentimetres(world.origin().z_cm(), unit.z_cm()))};
}

/// Puts the unit at the place, to the nearest centimetre from the land's
/// middle.
template <typename Unit>
void Put(Unit& unit, Position at) {
  unit.set_x_cm(at.x.centimetres());
  unit.set_z_cm(at.z.centimetres());
}

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_POSITIONS_H_
