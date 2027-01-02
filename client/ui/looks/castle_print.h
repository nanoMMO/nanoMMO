#ifndef NANOMMO_CLIENT_UI_LOOKS_CASTLE_PRINT_H_
#define NANOMMO_CLIENT_UI_LOOKS_CASTLE_PRINT_H_

#include <optional>

#include <raylib.h>

#include "common/terrain/terrain.h"

namespace nanommo::looks {

/// Map of a castle, a square around middle that extends half meters to each
/// side. level is empty for the view from outside.
struct CastlePrint {
  RenderTexture2D sheet{};
  Place middle;
  float half = 0.0f;
  std::optional<float> level;
};

/// Of the courts, in meters above the sea.
float CourtLevel(const Terrain& land);

/// Floor height of the storey, meters above the sea. nullopt outdoors.
std::optional<float> LevelAt(const Terrain& land, Vector3 at);

/// Roofs seen from the south, or for a level the walls, doorways and stairs.
/// land.castle() must not be null.
CastlePrint CutCastle(const Terrain& land, std::optional<float> level);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_CASTLE_PRINT_H_
