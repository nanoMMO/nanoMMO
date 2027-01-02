#ifndef NANOMMO_CLIENT_SCENERY_CUMULUS_H_
#define NANOMMO_CLIENT_SCENERY_CUMULUS_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

namespace nanommo {

/// Ball of a cloud that is one meter long in x, from the middle of the foot.
struct CloudLobe {
  Vector3 at{};
  float radius = 0.0f;
};

/// Mound of stacked balls over a flat foot at y = 0, the 3D form of FlatBank in
/// flat.glsl. `tall` is the height as a share of the length. The same for the
/// same seed.
std::vector<CloudLobe> CumulusLobes(uint32_t seed, float tall);

/// The outside of the lobes, cut flat at the foot, for clouds.vert. Leaves out
/// the faces inside other lobes. The caller frees it.
Mesh CumulusMesh(const std::vector<CloudLobe>& lobes);

/// `count` disks along the length that cover the lobes from above, for the
/// shade on the land.
std::vector<CloudLobe> CumulusShade(const std::vector<CloudLobe>& lobes,
                                    int count);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CUMULUS_H_
