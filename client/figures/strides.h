#ifndef NANOMMO_CLIENT_FIGURES_STRIDES_H_
#define NANOMMO_CLIENT_FIGURES_STRIDES_H_

#include "common/content/rig.pb.h"

namespace nanommo {

/// Gaits of an animal with four legs at `trot` and `gallop` m/s, in place of
/// the walk and the run of the rig. `height` is the animal's in meters.
///
/// Animals of different sizes move alike at the same Froude number.
///
/// ```
///   F = v^2 / (g h)      h  height of the hips
///   L = 2.4 h F^0.34     L  length of a stride
///   cycle = L / v
/// ```
rig::Rig KeepingUp(rig::Rig rig, float height, float trot, float gallop);

/// Of the clip's time in a second, for a gait made for `made` m/s at `speed`.
/// A body that goes faster takes longer strides too.
float StrideRate(float speed, float made);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_STRIDES_H_
