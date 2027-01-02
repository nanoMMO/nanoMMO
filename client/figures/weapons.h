#ifndef NANOMMO_CLIENT_FIGURES_WEAPONS_H_
#define NANOMMO_CLIENT_FIGURES_WEAPONS_H_

#include <vector>

#include "client/render/triangles.h"
#include "common/content/items.pb.h"

namespace nanommo {

/// From y = 0 to y = length, in meters, with a blade's flat along z.

std::vector<Face> ForgePolearm(const items::Polearm& polearm, float length);

std::vector<Face> ForgeAxe(const items::Axe& axe, float length);

std::vector<Face> ForgeMace(const items::Mace& mace, float length);

std::vector<Face> ForgePickaxe(const items::Pickaxe& pickaxe, float length);

/// Without the gem.
std::vector<Face> ForgeStaff(const items::Staff& staff, float length);

/// The gem alone, which glows.
std::vector<Face> ForgeGem(const items::Staff& staff, float length);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_WEAPONS_H_
