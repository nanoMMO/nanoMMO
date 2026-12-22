#ifndef NANOMMO_CLIENT_SCENERY_VISTA_H_
#define NANOMMO_CLIENT_SCENERY_VISTA_H_

#include <string>

#include <raylib.h>

namespace nanommo {

/// The land seen through a world's gate, as gate.frag draws it. The colors are
/// from 0 to 1, or past white for what shines.
struct Vista {
  /// Of the gate itself.
  Color light;
  /// The sky at the horizon and overhead.
  Vector3 low;
  Vector3 high;
  /// The slopes to the sun or the moon, its size, and how far it glows.
  Vector4 sun;
  Vector3 sun_color;
  Vector3 far;
  Vector3 near;
  Vector3 ground;
  /// How high the ridges are, how sharp, and the shares with snow and trees.
  Vector4 ridges;
  /// How far the ground mirrors, the stars, the northern lights and the clouds.
  Vector4 air;
  /// The color of what's in the air, and its speed down in m/s.
  Vector4 flakes;
};

/// By a hash of the world's name, which keeps it from one login to the next.
const Vista& VistaOf(const std::string& world);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_VISTA_H_
