#ifndef NANOMMO_CLIENT_FIGURES_SWORDS_H_
#define NANOMMO_CLIENT_FIGURES_SWORDS_H_

#include <vector>

#include "client/render/triangles.h"
#include "common/content/items.pb.h"

namespace nanommo {

/// A bar with sides around it, closed at both ends.
void AddBar(std::vector<Face>& faces, const std::vector<Vector3>& path,
            const std::vector<Vector2>& radii, int sides, float turn,
            const std::vector<Color>& colors);

/// From y = 0 at the pommel to y = 1 at the point, flat along z.
std::vector<Face> ForgeSword(const items::Sword& sword);

/// From y = 0 to its cork, round y.
std::vector<Face> ForgeFlask(const items::Flask& flask);

/// From y = 0 to y = 1, flat along z.
std::vector<Face> ForgeBone(const items::Bone& bone);

/// From y = 0 at its grip to y = 1 at its tip.
std::vector<Face> ForgePole(const items::Pole& pole);

/// Thicker, with its line and a float hanging from its tip, for its picture.
std::vector<Face> ForgeRodAndLine(const items::Pole& pole);

/// From y = 0 at its tail to y = 1 at its nose, flat along z.
std::vector<Face> ForgeFish(const items::Fish& fish);

/// Leaves out what glows, which ForgeGlow makes. Another look gives no faces.
std::vector<Face> ForgeItem(const items::Look& look);
bool Forged(const items::Look& look);

/// In degrees from pointing ahead.
float RaiseOf(const items::Look& look);

/// A staff's gem or a glowing edge, drawn apart with GlowOf's light.
std::vector<Face> ForgeGlow(const items::Look& look);
float GlowOf(const items::Look& look);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SWORDS_H_
