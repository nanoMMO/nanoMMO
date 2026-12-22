#ifndef NANOMMO_CLIENT_UI_LOOKS_CASTLE_PRINT_H_
#define NANOMMO_CLIENT_UI_LOOKS_CASTLE_PRINT_H_

#include <optional>

#include <raylib.h>

#include "common/terrain/terrain.h"

namespace nanommo::looks {

/// A castle on a clear square of its own, to lay over the land's map.
struct CastlePrint {
  RenderTexture2D sheet{};
  Place middle;
  float half = 0.0f;
  std::optional<float> level;
};

/// The floor that somebody under a castle's roof is on or nearest to, in meters
/// over the sea, or none for somebody in the open.
std::optional<float> LevelAt(const Terrain& land, Vector3 at);

/// Its roofs from the south, or for a level the walls, doorways and stairs
/// there. The land has storeys.
CastlePrint CutCastle(const Terrain& land, std::optional<float> level);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_CASTLE_PRINT_H_
