#ifndef NANOMMO_CLIENT_SWORDS_H_
#define NANOMMO_CLIENT_SWORDS_H_

#include <vector>

#include "client/triangles.h"
#include "common/content/items.pb.h"

namespace nanommo {

/// A sword forged from the parts the item's look gives it, and for the parts
/// it leaves out, those of the game's first sword, after Quaternius's model.
/// Its pommel's end is at y = 0 and its point at y = 1, with the blade's flat
/// facing along z, and its pieces are a flared pommel, a grip in turns of
/// wrapping, a guard whose ends bend, and a blade with a flat, bevelled edges
/// and a point.
std::vector<Face> ForgeSword(const items::Sword& sword);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SWORDS_H_
