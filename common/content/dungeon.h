#ifndef NANOMMO_COMMON_CONTENT_DUNGEON_H_
#define NANOMMO_COMMON_CONTENT_DUNGEON_H_

#include <cstdint>

#include "absl/status/status.h"

#include "common/content/dungeon.pb.h"
#include "common/content/world.pb.h"
#include "common/terrain/storeys.h"

namespace nanommo {

/// Meters from the middle of a device at which a player can use it.
inline constexpr float kDeviceReach = 3.0f;

/// Devices of a stage, limited by the bits of protocol.Dungeon.lit.
inline constexpr int kMostDevices = 32;

/// The bits of all devices of a stage.
uint32_t AllDevices(const dungeon::Stage& stage);

/// The closest device within reach, from 1, or 0. Leaves out those in `lit`.
/// x and z are from the middle of the land.
uint32_t DeviceBy(const dungeon::Stage& stage, uint32_t lit, float x, float z);

/// Adds the collision of the devices of a land to the castle.
void BlockDevices(const world::Land& land, StoreyPlan& plan);

/// CheckCastle() comes first.
absl::Status CheckStages(const world::Land& land);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_DUNGEON_H_
