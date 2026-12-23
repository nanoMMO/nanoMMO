#ifndef NANOMMO_COMMON_CONTENT_ROADS_H_
#define NANOMMO_COMMON_CONTENT_ROADS_H_

#include <vector>

#include "common/content/world.pb.h"
#include "common/terrain/bridges.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Catmull-Rom curve through the road's places, a point about each meter.
std::vector<Place> CurveOf(const world::Road& road);

struct RoadBridge {
  /// Without the end heights and the piles.
  Bridge deck;
  /// Index into Land.roads.
  int road = 0;
  /// False if the road ends before the deck does.
  bool whole = true;
  /// Largest distance between the road and the middle of the deck. Meters.
  float bend = 0.0f;
};

/// Bridges at the crossings of the land's roads and channels, by road and then
/// along it. Terrain::bridges() has the same order.
std::vector<RoadBridge> BridgesOf(const world::Land& land);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_ROADS_H_
