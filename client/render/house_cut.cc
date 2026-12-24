#include "client/render/house_cut.h"

#include <algorithm>
#include <array>
#include <cstddef>

#include "common/terrain/house_rooms.h"

namespace nanommo {

namespace {

// Meters past the inner face of the walls. A player is in from the doorway on,
// where no wall lets them, and is out again past its steps.
constexpr float kIn = HouseRoom::kWall + 0.15f;
constexpr float kOut = HouseRoom::kWall + 0.8f;

// Meters past a wall at which the camera is behind it, and back again.
constexpr float kBehind = 0.15f;

// Meters under the ceiling, whose beams would cover the lens.
constexpr float kBeams = 0.45f;

}  // namespace

void HouseCut::Update(Vector3 chest, Vector3 eye, const Terrain& terrain,
                      float seconds) {
  const auto holds = [&](int k, float grow) {
    const HouseRoom& room = terrain.rooms()[k];
    return room.Has(chest.x, chest.z, grow) && chest.y > room.level &&
           chest.y < room.level + room.ceiling;
  };
  if (inside_ >= static_cast<int>(terrain.rooms().size()) ||
      (inside_ >= 0 && !holds(inside_, kOut))) {
    inside_ = -1;
  }
  if (inside_ < 0) {
    const int room = terrain.RoomWith(chest.x, chest.z, kIn);
    if (room >= 0 && holds(room, kIn)) {
      inside_ = room;
      if (room_ != room) {
        room_ = room;
        left_ = Whole();
      }
    }
  }
  if (room_ < 0) {
    return;
  }
  std::array<bool, kHouseParts> stays;
  stays.fill(true);
  if (inside_ == room_) {
    const HouseRoom& room = terrain.rooms()[room_];
    const auto [across, ahead] = room.From(eye.x, eye.z);
    const std::array<float, 4> past = {
        ahead - room.half_z, across - room.half_x, -ahead - room.half_z,
        -across - room.half_x};
    for (std::size_t side = 0; side < past.size(); ++side) {
      const bool gone = left_.at(side) < 1.0f;
      stays.at(side) = past.at(side) < (gone ? -kBehind : kBehind);
    }
    constexpr auto kCeiling = static_cast<std::size_t>(HousePart::kCeiling);
    stays.at(kCeiling) =
        eye.y < room.level + room.ceiling - kBeams -
                    (left_.at(kCeiling) < 1.0f ? kBehind : 0.0f);
    stays.at(static_cast<std::size_t>(HousePart::kShell)) = false;
  }
  for (std::size_t part = 0; part < left_.size(); ++part) {
    const float step = seconds / kFades;
    left_.at(part) = std::clamp(
        left_.at(part) + (stays.at(part) ? step : -step), 0.0f, 1.0f);
  }
  if (inside_ < 0 &&
      std::ranges::all_of(left_, [](float left) { return left >= 1.0f; })) {
    room_ = -1;
  }
}

}  // namespace nanommo
