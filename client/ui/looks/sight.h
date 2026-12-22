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

/// What stands between the camera and a head, from the land's plan, with
/// heights that are near enough for a name.
class Sight {
 public:
  /// With the trees near the eye, for a frame's worth of heads. What gives way
  /// to the camera hides none of them.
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

/// How much of each name shows, looked at a few at a time.
class Seen {
 public:
  /// From 0 to 1. A head that's new is looked at at once.
  float Of(const Sight& sight, uint64_t who, Vector3 head, int frame,
           float seconds);

  /// Those that haven't been asked about for a while.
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
