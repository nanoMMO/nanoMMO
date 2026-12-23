#ifndef NANOMMO_CLIENT_UI_LOOKS_SIGHT_H_
#define NANOMMO_CLIENT_UI_LOOKS_SIGHT_H_

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

#include <raylib.h>

#include "client/render/parting.h"
#include "common/terrain/terrain.h"

namespace nanommo::looks {

/// Occlusion test for nameplates against terrain, buildings and trees,
/// with approximate heights.
class Sight {
 public:
  /// Valid for one frame, since it collects the trees near the camera. Geometry
  /// cut away by parting doesn't occlude.
  Sight(const Terrain& land, Vector3 eye,
        const std::optional<Parting>& parting = std::nullopt);

  bool Hides(Vector3 head) const;

 private:
  bool BehindTheGround(Vector3 head) const;
  bool BehindABuilding(Vector3 head) const;
  bool BehindATree(Vector3 head) const;
  bool Parted(Vector3 at, Parting::Of what) const;

  const Terrain* land_;
  Vector3 eye_;
  std::optional<Parting> parting_;
  std::vector<Tree> trees_;
};

/// Visibility of names, with each head tested once in several frames.
class Seen {
 public:
  /// Opacity in [0, 1]. New heads are tested at once.
  float Of(const Sight& sight, uint64_t who, Vector3 head, int frame,
           float seconds);

  /// Drops heads that Of() wasn't called for in a while.
  void Forget(int frame);

 private:
  struct Head {
    bool hidden = false;
    float shown = 0.0f;
    int looked = 0;
    int asked = 0;
  };
  std::unordered_map<uint64_t, Head> heads_;
};

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_SIGHT_H_
