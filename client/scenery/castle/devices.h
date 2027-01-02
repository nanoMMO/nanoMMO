#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_DEVICES_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_DEVICES_H_

#include <raylib.h>

#include "client/scenery/castle/parts.h"
#include "common/terrain/storeys.h"

namespace nanommo {

/// An iron bowl of coal on three legs, without the fire.
void AddBrazier(Works& works, const Quarry& quarry, Vector3 foot);
void AddBrazierFire(Works& works, const Quarry& quarry, Vector3 foot);
Lamp BrazierLamp(Vector3 foot);

/// Two posts with a beam, which runs from west to east, and the height that
/// the bell hangs from. `size` is the height of the bell in meters.
void AddBellFrame(Works& works, const Quarry& quarry, Vector3 foot, float size);
float BellHangs(float size);
/// Hangs from the origin.
void AddBell(Works& works, const Quarry& quarry, float size);

/// A portcullis that fills the doorway.
void AddGrille(Works& works, const Quarry& quarry, const Doorway& door);
/// Meters up from there with the spikes still in the arch.
float GrilleLift(const Doorway& door);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_DEVICES_H_
