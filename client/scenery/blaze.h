#ifndef NANOMMO_CLIENT_SCENERY_BLAZE_H_
#define NANOMMO_CLIENT_SCENERY_BLAZE_H_

#include <functional>

#include "client/figures/animator.h"
#include "client/scenery/flames.h"

namespace nanommo {

/// Adds the flames of a figure that burns. The tall ones stand behind the body,
/// which stays dark before them. In lava they start at `surface`, the height of
/// the waves at a place in meters, and grow as the figure chars.
void AddBlaze(const Figure& figure,
              const std::function<float(float x, float z)>& surface,
              Fires& fires);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_BLAZE_H_
