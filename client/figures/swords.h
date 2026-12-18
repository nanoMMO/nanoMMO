#ifndef NANOMMO_CLIENT_FIGURES_SWORDS_H_
#define NANOMMO_CLIENT_FIGURES_SWORDS_H_

#include <vector>

#include "client/render/triangles.h"
#include "common/content/items.pb.h"

namespace nanommo {

/// A bar along the path, with sides around it, reaching as far as the radii
/// there, along the bar's up and its depth, closed at both ends, each stretch
/// of it in its colour, which the weapons of weapons.cc are built from too.
void AddBar(std::vector<Face>& faces, const std::vector<Vector3>& path,
            const std::vector<Vector2>& radii, int sides, float turn,
            const std::vector<Color>& colors);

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

/// What the look makes in code, a sword, a polearm, an axe, a mace, a staff,
/// a flask, a bone or a rod, or no faces for another look. A staff's gem and
/// a glowing edge are left out, as ForgeGlow makes them.
std::vector<Face> ForgeItem(const items::Look& look);
bool Forged(const items::Look& look);

/// How far the hand raises the look's weapon from pointing ahead, in
/// degrees, which is its own raise, or -20, 25 for a polearm, or 70 for a
/// staff.
float RaiseOf(const items::Look& look);

/// What of the look glows, drawn apart from the rest with GlowOf's light of
/// its own, which is a staff's gem or the faces in a glowing edge's colour,
/// or no faces for another look.
std::vector<Face> ForgeGlow(const items::Look& look);
float GlowOf(const items::Look& look);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SWORDS_H_
