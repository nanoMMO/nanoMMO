#ifndef NANOMMO_CLIENT_FIGURES_WEAPONS_H_
#define NANOMMO_CLIENT_FIGURES_WEAPONS_H_

#include <vector>

#include "client/render/triangles.h"
#include "common/content/items.pb.h"

namespace nanommo {

// The weapons forged in code besides the sword, each from its foot at y = 0
// to its top at y = length, in metres, from the parts of the item's look and
// a plain one's for those it leaves out (Filled, common/content/weapons.h).
// A blade's flat faces along z, and its edge, or an axe's, points along +x.

/// A spear or another polearm: a shaft with its bands, a butt, a socket, a
/// tassel and a head of one of five shapes.
std::vector<Face> ForgePolearm(const items::Polearm& polearm, float length);

/// An axe: a haft wrapped at its foot, an eye round its top, and one blade,
/// with a spike or a poll behind it, or two blades.
std::vector<Face> ForgeAxe(const items::Axe& axe, float length);

/// A hammer or a mace: a haft with a pommel and a head of steel.
std::vector<Face> ForgeMace(const items::Mace& mace, float length);

/// A staff without its gem: the strands of its shaft, its knots, the cup at
/// its top and the prongs round the gem.
std::vector<Face> ForgeStaff(const items::Staff& staff, float length);

/// The staff's gem alone, which glows.
std::vector<Face> ForgeGem(const items::Staff& staff, float length);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_WEAPONS_H_
