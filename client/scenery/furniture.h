#ifndef NANOMMO_CLIENT_SCENERY_FURNITURE_H_
#define NANOMMO_CLIENT_SCENERY_FURNITURE_H_

#include <array>
#include <vector>

#include <raylib.h>

#include "client/scenery/carpentry.h"
#include "client/scenery/room_walls.h"
#include "common/content/furniture.h"
#include "common/content/world.pb.h"
#include "common/terrain/house_rooms.h"

namespace nanommo {

/// What the pieces of a room are painted by.
struct RoomStyle {
  /// Decides the goods on the shelves and the tables, with the use of a room
  /// that has no trade.
  world::Trade trade = world::TRADE_NONE;
  Home home = Home::kCottage;
  Color wood{};
  /// Of hearths.
  Color stone{};
  /// Of rugs, blankets and shields.
  Color cloth{};
  /// Height of the floor over the ground, and of the ceiling over the floor.
  float floor = 0.0f;
  float ceiling = 2.4f;
};

/// Height that a piece is drawn with. It ends under the sill of a window that
/// it would cover, by the openings of the wall.
float HighOf(const Furniture& piece, const std::vector<WallOpening>& openings,
             const RoomStyle& style);

/// Draws the furniture of a room into the `inside` of the house, by the
/// openings of the walls by their quarter.
void AddFurniture(Carpenter& carpenter, const HouseRoom& room,
                  const std::array<std::vector<WallOpening>, 4>& openings,
                  const RoomStyle& style);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FURNITURE_H_
