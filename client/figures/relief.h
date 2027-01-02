#ifndef NANOMMO_CLIENT_FIGURES_RELIEF_H_
#define NANOMMO_CLIENT_FIGURES_RELIEF_H_

#include <span>

#include <raylib.h>

#include "client/figures/pieces.h"

namespace nanommo {

/// A place along something low that lies on the ground.
struct Station {
  Vector3 at;
  /// Level, a unit long, to the left of the way.
  Vector3 side;
  /// Half the width, and the height, in meters. A width of 0 ends in a point.
  float wide = 0.1f;
  float tall = 0.05f;
};

/// A corner of the cross-section, in shares of the width and the height. The
/// color and the glow are those of the face from it to the next.
struct Edge {
  float across = 0.0f;
  float up = 0.0f;
  Color color = WHITE;
  float glow = 0.0f;
};

/// Draws a cross-section out along the stations, as flat faces in the light.
///
///         crest             lip    lip
///        /     \            / \    / \      raised
///   ____/       \____   ___/   \__/   \___
///         a ridge           a groove
void AddRelief(Pieces& pieces, std::span<const Station> stations,
               std::span<const Edge> section, const Finish& finish);

/// The corners of a groove with a bed between two lips, or of the lips alone
/// over a bed that's drawn already.
struct Groove {
  Color lip = BROWN;
  Color bed = BLACK;
  float glow = 0.0f;
  bool filled = true;
};
void AddGroove(Pieces& pieces, std::span<const Station> stations,
               const Groove& groove, float left);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_RELIEF_H_
