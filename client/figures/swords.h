#ifndef NANOMMO_CLIENT_FIGURES_SWORDS_H_
#define NANOMMO_CLIENT_FIGURES_SWORDS_H_

#include <vector>

#include "client/render/triangles.h"
#include "common/content/items.pb.h"

namespace nanommo {

/// A sword forged from the parts of the item look, taking the game's first
/// sword, after Quaternius's model, for those it leaves out. The pommel end is
/// at y = 0 and the point at y = 1, with the blade's flat facing along z.
std::vector<Face> ForgeSword(const items::Sword& sword);

/// A potion's flask, from its bottom at y = 0 up to its cork, round y.
std::vector<Face> ForgeFlask(const items::Flask& flask);

/// A bone, from its knuckles at y = 0 to those at y = 1, flat along z.
std::vector<Face> ForgeBone(const items::Bone& bone);

/// A fishing rod, from the bottom of its cork grip at y = 0 to its tip at
/// y = 1, with a reel above the grip.
std::vector<Face> ForgePole(const items::Pole& pole);

/// What the look makes in code, a sword, a flask, a bone or a rod, or no
/// faces for another look.
std::vector<Face> ForgeItem(const items::Look& look);
bool Forged(const items::Look& look);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SWORDS_H_
