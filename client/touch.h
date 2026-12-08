#ifndef NANOMMO_CLIENT_TOUCH_H_
#define NANOMMO_CLIENT_TOUCH_H_

#include <raylib.h>

#include <optional>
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

/// A disc on the screen, in points, as our own buttons are.
struct Circle {
  Vector2 centre{};
  float radius = 0.0f;

  bool Contains(Vector2 point) const;
};

/// What a finger is for, from where it landed. It keeps it until it lifts, so
/// a thumb that walks off the stick into the world keeps walking.
enum class Owner { kWindow, kButton, kStick, kWorld };

/// What's on the screen where a finger lands, which is the GUI's windows, as
/// they were last frame, our own buttons, by their place in the list, and the
/// stick's zone. The rest is the world's.
struct Zones {
  std::vector<Box> windows;
  std::vector<Circle> buttons;
  Box stick;
};

/// A finger that's down, from where it landed to where it is.
struct Finger {
  int id = 0;
  Owner owner = Owner::kWorld;
  /// Which of the buttons it landed on, or -1.
  int button = -1;
  /// Whether it landed this frame.
  bool landing = true;
  Vector2 landed{};
  Vector2 at{};
  /// Where it was last frame.
  Vector2 was{};
  /// How long it's been down, in seconds.
  float held = 0.0f;
  /// The farthest it's been from where it landed, in points.
  float strayed = 0.0f;
};

/// A finger the world owns that lifted within this many seconds, and within
/// kStill points of where it landed, is a tap.
inline constexpr float kTapSeconds = 0.3f;

/// How far a finger can wobble, in points, and still be held still. Past it,
/// one the world owns drags. Where the screen is measured in pixels, as on
/// Android, this and the other lengths here are PixelsPerPoint() times as
/// many.
inline constexpr float kStill = 12.0f;

/// A finger held still this long, in seconds, is a long press.
inline constexpr float kLongPress = 0.5f;

/// Each finger on the screen, by its id, from frame to frame, with what it's
/// for. We keep them ourselves, as a page tells the GUI of the first finger
/// alone, and raylib calls a second one the right button.
class Fingers {
 public:
  /// Takes the frame's fingers, the seconds since the last frame's.
  void Update(std::span<const TouchPoint> points, const Zones& zones,
              float seconds);

  /// Forgets the fingers that are down, which Android has taken for a gesture
  /// of its own, such as Back from the screen's edge, and none of them lifts
  /// or taps.
  void Cancel() { down_.clear(); }

  const std::vector<Finger>& down() const { return down_; }

  /// The first finger down with the owner, or null.
  const Finger* Owned(Owner owner) const;

  /// Whether a finger landed on the button this frame.
  bool Pressed(int button) const;

  /// Whether a finger that landed on the button is still down.
  bool Held(int button) const;

  /// Whether a finger lifted this frame, and where it was.
  bool lifted() const { return lifted_.has_value(); }
  std::optional<Vector2> lifted_at() const { return lifted_; }

  /// Where a finger on one of the GUI's windows is, the frame it's been held
  /// still for half a second.
  std::optional<Vector2> long_press() const { return long_press_; }

  /// Where the stick's base was last, once a thumb has held it.
  std::optional<Vector2> last_stick() const { return last_stick_; }

  /// Where the world was tapped this frame, if it was.
  std::optional<Vector2> tap() const { return tap_; }

  /// How far the world's finger moved this frame, in points, while it's the
  /// world's one finger and it's dragging.
  Vector2 drag() const { return drag_; }

  /// How far apart the world's two fingers are, over how far apart they were
  /// last frame, which is over one as they spread, under one as they close,
  /// and one otherwise.
  float pinch() const { return pinch_; }

 private:
  std::vector<Finger> down_;
  std::optional<Vector2> lifted_;
  std::optional<Vector2> long_press_;
  std::optional<Vector2> last_stick_;
  std::optional<Vector2> tap_;
  Vector2 drag_{};
  float pinch_ = 1.0f;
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

/// The buttons a thumb fights with and where it walks, on a touch screen, in
/// its own points. The attack button is in the bottom right corner, with the
/// skills in two arcs round it and a button for their next page, and the
/// stick's zone is the left 40% of the screen, below its top quarter.
struct TouchControls {
  Circle attack;
  Circle page;
  std::vector<Circle> skills;
  Box stick;
  /// Where the stick's ring shows before a thumb has held it.
  Circle stick_rest;

  /// The buttons, as Zones has them, with the attack button first, the page's
  /// next, and the skills after them.
  std::vector<Circle> Buttons() const;
};

inline constexpr int kAttackButton = 0;
inline constexpr int kPageButton = 1;
/// The skill's button, by its place on the arcs.
inline constexpr int SkillButton(int skill) { return 2 + skill; }

/// The touch controls inside the screen's rectangle, in points.
TouchControls TouchControlsIn(Box screen);

/// The stick, while a thumb holds it, with its base, a ring as far as it
/// reaches, and its knob, and otherwise a faint ring where it was last.
void DrawStick(const Fingers& fingers, const TouchControls& controls);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_TOUCH_H_
