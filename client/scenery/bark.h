#ifndef NANOMMO_CLIENT_SCENERY_BARK_H_
#define NANOMMO_CLIENT_SCENERY_BARK_H_

#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "common/content/world.pb.h"

namespace nanommo {

/// Numbered as in bark.glsl.
enum class Rind { kGrooved = 1, kScaled = 2, kBanded = 3, kCharred = 4 };

/// `usual` for a tree that doesn't say.
Rind RindOf(world::Bark::Kind bark, Rind usual);

/// Grooves around a limb of that radius in meters, a multiple of 4 up to 60.
int GroovesOf(float radius);

/// A corner's place on the bark of its limb for Face::grain, which bark.glsl
/// draws by.
///
/// ```
///   x   64 * rind + 1 + grooves around the limb
///   y   meters along the limb
/// ```
Vector2 BarkGrain(Rind rind, float grooves, float along);

/// The same for a corner of a sawn end, which shows rings. In meters from the
/// heart of the wood, up to 0.6 to each side.
Vector2 SawnGrain(Vector2 from_heart);

/// Moves the faces that have a place on a limb out of `faces`.
std::vector<Face> TakeBark(std::vector<Face>& faces);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_BARK_H_
