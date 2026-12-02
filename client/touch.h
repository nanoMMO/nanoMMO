#ifndef NANOMMO_CLIENT_TOUCH_H_
#define NANOMMO_CLIENT_TOUCH_H_

#include <raylib.h>

#include <span>
#include <vector>

namespace nanommo {

/// A finger on the screen this frame, as raylib has it, by an id that stays
/// the same while it's down, and where it is, in points.
struct TouchPoint {
  int id = 0;
  Vector2 at{};
};

/// A rectangle on the screen, in points.
struct Box {
  Vector2 min{};
  Vector2 max{};

  bool Contains(Vector2 point) const;
};

/// What a finger is for, from where it landed. It keeps it until it lifts, so
/// a thumb that walks off the stick into the world keeps walking.
enum class Owner { kWindow, kStick, kWorld };

/// What's on the screen where a finger lands, which is the GUI's windows, as
/// they were last frame, and the stick's zone. The rest is the world's.
struct Zones {
  std::vector<Box> windows;
  Box stick;
};

/// A finger that's down, from where it landed to where it is.
struct Finger {
  int id = 0;
  Owner owner = Owner::kWorld;
  Vector2 landed{};
  Vector2 at{};
  /// How long it's been down, in seconds.
  float held = 0.0f;
  /// The farthest it's been from where it landed, in points.
  float strayed = 0.0f;
};

/// Each finger on the screen, by its id, from frame to frame, with what it's
/// for. We keep them ourselves, as a page tells the GUI of the first finger
/// alone, and raylib calls a second one the right button.
class Fingers {
 public:
  /// Takes the frame's fingers, the seconds since the last frame's.
  void Update(std::span<const TouchPoint> points, const Zones& zones,
              float seconds);

  const std::vector<Finger>& down() const { return down_; }

  /// The first finger down with the owner, or null.
  const Finger* Owned(Owner owner) const;

 private:
  std::vector<Finger> down_;
};

/// How far the stick's knob goes from its base, in the screen's own points.
inline constexpr float kStickReach = 56.0f;

/// Where the knob is, which follows the thumb from the base, no farther than
/// the reach.
Vector2 StickKnob(Vector2 base, Vector2 thumb);

/// Which way the stick walks, as the keys do, with x to the right and z
/// towards the camera. It's at full length, at whatever angle, and zero inside
/// its dead zone, 12% of its reach.
Vector3 StickMovement(Vector2 base, Vector2 thumb);

/// Whether it's pushed past 75% of its reach, which runs.
bool StickRunning(Vector2 base, Vector2 thumb);

/// Where a thumb lands to walk, which is the left 40% of the screen, below its
/// top quarter. The stick floats, with its base where the thumb landed.
Box StickZone(Vector2 display);

/// The stick, while a thumb holds it, with its base, a ring as far as it
/// reaches, and its knob.
void DrawStick(const Fingers& fingers);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_TOUCH_H_
