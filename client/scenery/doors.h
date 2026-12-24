#ifndef NANOMMO_CLIENT_SCENERY_DOORS_H_
#define NANOMMO_CLIENT_SCENERY_DOORS_H_

#include <span>
#include <vector>

#include <raylib.h>

#include "client/scenery/carpentry.h"
#include "client/scenery/lamplight.h"

namespace nanommo {

/// A body near a door.
struct Passer {
  Vector3 at{};
  /// False for an NPC that stands still, which would hold the door by its place
  /// open all day, and for a monster. They push it where they walk into it.
  bool opens = true;
};

/// Radians from closed after a time step, short of the bodies in the way.
///
/// ```
///      0   hinge o------------- across
///                | .    body
///                |    .  ( )
///      90°       |       .
///             inward
/// ```
float Swung(const HungDoor& door, float angle, std::span<const Passer> passers,
            float seconds);

/// A place on a door at an angle, by where it is when closed. Turns it round
/// the hinge line, which leans with the wall, and keeps its height.
Vector3 Turned(const HungDoor& door, Vector3 at, float angle);

/// The doors of a town, as one mesh.
class Doors {
 public:
  /// Meters from the middle of the doorway.
  static constexpr float kNear = 2.6f;
  static constexpr float kOpen = 88.0f * DEG2RAD;
  /// Where someone in the way can push it to.
  static constexpr float kWidest = 102.0f * DEG2RAD;

  Doors(std::vector<HungDoor> doors, const Lamplight& lamplight, Shader shader);
  ~Doors();

  Doors(const Doors&) = delete;
  Doors& operator=(const Doors&) = delete;

  void Update(std::span<const Passer> passers, float seconds);

  void Draw() const;

  int triangles() const { return triangles_; }

 private:
  void Turn(int door);

  std::vector<HungDoor> doors_;
  /// Radians from closed.
  std::vector<float> angles_;
  /// By door, and the number of triangles at the end.
  std::vector<int> firsts_;
  Model model_{};
  int triangles_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_DOORS_H_
