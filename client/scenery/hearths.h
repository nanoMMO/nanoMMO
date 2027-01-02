#ifndef NANOMMO_CLIENT_SCENERY_HEARTHS_H_
#define NANOMMO_CLIENT_SCENERY_HEARTHS_H_

#include <cstdint>

#include <raylib.h>

#include "client/scenery/carpentry.h"
#include "client/scenery/joinery.h"
#include "client/scenery/wares.h"

namespace nanommo {

/// What a fire is for.
enum class HearthUse : uint8_t { kWarmth, kCooking, kForge };

struct HearthLook {
  HearthUse use = HearthUse::kWarmth;
  /// Of the ceiling over the floor, where the chimney breast ends.
  float ceiling = 2.4f;
  Color stone{};
  Color wood{};
};

/// A fireplace of stones with a beam over the fire, and what stands on the
/// beam. Adds the flame and the light of it as well.
///
/// ```
///        |____|       chimney breast, up to the ceiling
///       /______\
///      |________|     beam
///      |#|    |#|
///      |#| () |#|     fire on the logs
///    __|#|_\/_|#|__   hearthstone
/// ```
void AddFireplace(const WallSpot& spot, BuiltParts& parts,
                  const PieceSize& size, const HearthLook& look);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_HEARTHS_H_
