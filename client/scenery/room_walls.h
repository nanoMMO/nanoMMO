#ifndef NANOMMO_CLIENT_SCENERY_ROOM_WALLS_H_
#define NANOMMO_CLIENT_SCENERY_ROOM_WALLS_H_

#include <functional>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"

namespace nanommo {

/// In meters along a side and up it.
struct Hole {
  float left = 0.0f;
  float right = 0.0f;
  float low = 0.0f;
  float high = 0.0f;
};

/// A hole through a wall for a window or a door.
struct WallOpening {
  Hole hole;
  /// Height of the arch over hole.high, drawn in `segments`. 0 for a flat top.
  float rise = 0.0f;
  int segments = 1;
  Color lining{};

  /// Height of its upper edge, which is straight between Lines().
  float Top(float u) const;
  /// Places along the wall where its outline has corners, at most a meter
  /// apart.
  std::vector<float> Lines() const;
};

/// One face of a building and of the room behind it.
///
/// ```
///   -half                         half
///     +-----+  opening  +----------+    off = 0
///      \    |  lining   |         /
///       +---+           +--------+      off = -thick
///    -inner                    inner
/// ```
struct RoomWall {
  /// Place by meters along the wall, up it and out of it.
  std::function<Vector3(float u, float y, float off)> at;
  float half = 0.0f;
  float inner = 0.0f;
  float thick = 0.0f;
  std::vector<WallOpening> openings;
};

/// Color of a panel by its left end and the middle height of a triangle on it.
using PanelPaint = std::function<Color(float u, float y)>;

/// A wall's surface between two heights, less its openings. The openings that
/// aren't between the heights belong to another storey.
class WallSheet {
 public:
  using Height = std::function<float(float u)>;

  /// `across` are places along the wall from end to end, of which it leaves out
  /// those at an opening. `rows` cuts the wall in rows as well.
  WallSheet(const RoomWall& wall, std::span<const float> across,
            const Height& low, const Height& high, bool rows);

  /// The places along the wall that have corners.
  std::vector<float> Across() const;

  /// Faces out of the wall, or into it for a negative `facing`.
  void AddTo(std::vector<Face>& faces, float off, float facing,
             const PanelPaint& paint) const;

 private:
  /// Corners up the wall, from the lowest.
  struct Line {
    float u = 0.0f;
    std::vector<float> stops;
  };

  const RoomWall& wall_;
  std::vector<const WallOpening*> openings_;
  std::vector<Line> lines_;
};

/// The walls round a storey or a tower, seen from outside or from within.
/// Closed once it has all walls and both caps.
class RoomShell {
 public:
  RoomShell(std::span<const RoomWall> walls, bool inside, float low,
            float high);

  /// With the linings of its openings for a shell seen from within.
  void AddWall(std::vector<Face>& faces, int wall,
               const PanelPaint& paint) const;
  void AddFloor(std::vector<Face>& faces, Color color) const;
  void AddCeiling(std::vector<Face>& faces, Color color) const;

 private:
  void AddCap(std::vector<Face>& faces, float y, Color color) const;

  std::span<const RoomWall> walls_;
  bool inside_ = false;
  float low_ = 0.0f;
  float high_ = 0.0f;
  std::vector<WallSheet> sheets_;
};

/// A box behind an opening that reaches `deep` meters into the wall.
void AddNiche(std::vector<Face>& faces, const RoomWall& wall,
              const WallOpening& opening, float deep, Color back);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_ROOM_WALLS_H_
