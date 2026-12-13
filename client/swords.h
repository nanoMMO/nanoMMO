#ifndef NANOMMO_CLIENT_SWORDS_H_
#define NANOMMO_CLIENT_SWORDS_H_

#include <vector>

#include "client/triangles.h"
#include "common/content/items.pb.h"

namespace nanommo {

/// A sword forged from the parts of the item look, taking the game's first
/// sword, after Quaternius's model, for those it leaves out. The pommel end is
/// at y = 0 and the point at y = 1, with the blade's flat facing along z.
std::vector<Face> ForgeSword(const items::Sword& sword);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SWORDS_H_
