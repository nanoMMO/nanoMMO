#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_MODEL_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_MODEL_H_

#include <vector>

#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "client/scenery/castle/parts.h"
#include "common/content/castle.pb.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// All of a castle's triangles, by the parts that are drawn together.
struct CastleModel {
  struct Part {
    Works works;
    /// Drawn from this near alone, or 0 for a part seen from afar.
    float near = 0.0f;
    bool inside = false;
  };

  std::vector<Part> parts;
  /// What burns inside, whose light the walls have in their corners.
  std::vector<Lamp> lamps;
  /// What burns in the open.
  std::vector<Lamp> lanterns;
  std::vector<Spout> spouts;
  /// Under a roof, with walls round them.
  std::vector<BoundingBox> rooms;
};

/// The castle and its storeys are around the middle of their land.
CastleModel ModelOf(const castle::Castle& castle, const Storeys& storeys,
                    const Look& look);

/// To where the middle of its land is in the world.
void Move(CastleModel& model, Place middle);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_MODEL_H_
