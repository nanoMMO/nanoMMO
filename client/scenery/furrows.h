#ifndef NANOMMO_CLIENT_SCENERY_FURROWS_H_
#define NANOMMO_CLIENT_SCENERY_FURROWS_H_

#include "client/scenery/carpentry.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The turned earth of a plowed field, the line that it ends at and the plow.
///
/// ```
///          __            __            crest, up to 18 cm over the ground
///        _/  \__       _/  \__
///   ____/       \_____/       \____    a furrow between two ridges
/// ```
BuiltParts BuildPlowedField(const Terrain& terrain,
                            const world::PlowedField& field);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FURROWS_H_
