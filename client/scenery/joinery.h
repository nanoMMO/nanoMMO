#ifndef NANOMMO_CLIENT_SCENERY_JOINERY_H_
#define NANOMMO_CLIENT_SCENERY_JOINERY_H_

#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "client/scenery/wares.h"

namespace nanommo {

/// Of a piece that stands with the middle of the back at a WallSpot. Meters.
struct PieceSize {
  float half = 0.5f;
  float deep = 0.5f;
  float high = 1.0f;
};

/// Two doors with painted panels. Under a window it is a low cupboard.
void AddWardrobe(const WallSpot& spot, std::vector<Face>& faces,
                 const PieceSize& size, Color wood, Color paint);

/// A cupboard with drawers, and plates in a rack over it where there is room.
void AddDresser(const WallSpot& spot, std::vector<Face>& faces,
                const PieceSize& size, Color wood, Color paint);

/// With what the owner writes, and a chair that takes the front of the depth.
void AddDesk(const WallSpot& spot, std::vector<Face>& faces,
             const PieceSize& size, Color wood, Color cloth);

/// Two beds over one another and a ladder. Under a window there is one.
void AddBunk(const WallSpot& spot, std::vector<Face>& faces,
             const PieceSize& size, Color wood, Color cloth);

void AddCradle(const WallSpot& spot, std::vector<Face>& faces,
               const PieceSize& size, Color wood, Color cloth);

/// With a cushion on it.
void AddBench(const WallSpot& spot, std::vector<Face>& faces,
              const PieceSize& size, Color wood, Color cloth);

/// Of squares in shades of a cloth, on a mattress whose top is at `low.y`.
void AddQuilt(const WallSpot& spot, std::vector<Face>& faces, Vector3 low,
              Vector3 high, Color cloth);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_JOINERY_H_
