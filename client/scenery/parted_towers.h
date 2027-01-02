#ifndef NANOMMO_CLIENT_SCENERY_PARTED_TOWERS_H_
#define NANOMMO_CLIENT_SCENERY_PARTED_TOWERS_H_

#include <functional>
#include <optional>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/render/cube_batch.h"
#include "client/render/parting.h"
#include "client/render/uniforms.h"

namespace nanommo {

/// The towers of Campus Martius that stand between the camera and the player.
/// Their stones give way as street furniture does, see Parting.
class PartedTowers {
 public:
  /// Picks them for a frame. The figures have to stay where they are until the
  /// next call. A fallen or crumbling tower stays solid.
  void Pick(const Camera3D& camera, std::span<const Figure> figures);
  void Clear();

  bool empty() const { return towers_.empty(); }
  /// By the address of the figure.
  bool Has(const Figure& figure) const;

  /// Draws the stones that still stand, with parting.frag in the light of the
  /// frame. Returns the number of stones.
  int Draw(const Uniforms& parting, const CubeBatch& cubes,
           const std::function<bool(const Figure&)>& shown,
           const std::function<Color(const Figure&)>& rock) const;

 private:
  std::optional<Parting> gives_;
  std::vector<const Figure*> towers_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_PARTED_TOWERS_H_
