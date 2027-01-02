#ifndef NANOMMO_COMMON_CONTENT_FURNITURE_H_
#define NANOMMO_COMMON_CONTENT_FURNITURE_H_

#include <cstdint>
#include <vector>

#include "common/content/world.pb.h"
#include "common/terrain/house_rooms.h"

namespace nanommo {

/// What a room without a trade is for.
enum class Home : uint8_t {
  kCottage,
  kKitchen,
  kStudy,
  kWeaver,
  kParlor,
  kNursery,
  kGarden,
  kBedroom,
  kStore
};

/// Of a storey, counted from 0 at the ground. Bedrooms and stores are upstairs,
/// and rooms with a hearth on the ground.
Home HomeOf(uint32_t quirks, int storey);

/// Furniture for the size and the door of a room. A house without a trade is a
/// home, one of several by the quirks. The server and the clients place it
/// alike, since bodies walk around it.
///
/// ```
///   +--------------------+
///   | bed   chest  hearth|   back
///   |       +------+     |
///   |  far  | free | near|   `far` is the side away from the door
///   |       +-+  +-+     |
///   | table   |  | plant |
///   +---------+--+-------+   front
/// ```
std::vector<Furniture> FurnitureOf(const HouseRoom& room, world::Trade trade,
                                   uint32_t quirks);

/// For a storey that is seen through the windows alone. It has no door.
std::vector<Furniture> UpstairsOf(const HouseRoom& room, uint32_t quirks,
                                  int storey);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_FURNITURE_H_
