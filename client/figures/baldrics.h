#ifndef NANOMMO_CLIENT_FIGURES_BALDRICS_H_
#define NANOMMO_CLIENT_FIGURES_BALDRICS_H_

#include <set>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/figures/skin.h"
#include "client/figures/slings.h"
#include "client/figures/straps.h"

namespace nanommo {

/// Where a strap pulled tight around something lies.
struct TautLoop {
  /// On the plane of the strap, inside of what it goes around.
  Vector3 middle{};
  /// Unit vector out of that plane.
  Vector3 across{};
  float width = 0.0f;
  /// How far it stays off the surface.
  float off = 0.0f;
  /// The longest way between two places.
  float step = 0.0f;
};

/// The places of a tight strap in order, on the convex outline of a cut through
/// the triangles, which bridges hollows as leather does. Empty if `middle`
/// isn't inside of them.
std::vector<StrapPlace> TautRound(std::span<const SkinSpot> triangles,
                                  const TautLoop& loop);

/// The triangles of a mesh, less those on the bones to leave out.
std::vector<SkinSpot> SpotsOf(const Mesh& mesh, const std::set<int>& without);

/// The strap that carries a weapon on the back, over the triangles of a torso
/// and what it wears. In meters, on the rig as it stands. `side` is -1 for a
/// weapon of the right hand and 1 for the left. `layer` counts the straps
/// under it.
std::vector<SkinCorner> BaldricRound(std::span<const SkinSpot> torso,
                                     float side, int layer);

/// The two bands that hold a weapon to the strap, in the space of Sling.
std::vector<SkinCorner> BandsRound(std::span<const SkinSpot> weapon,
                                   const Sling& sling);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_BALDRICS_H_
