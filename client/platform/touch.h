#ifndef NANOMMO_CLIENT_PLATFORM_TOUCH_H_
#define NANOMMO_CLIENT_PLATFORM_TOUCH_H_

#include <optional>
#include <span>
#include <vector>

#include <raylib.h>

namespace nanommo {

/// The id stays the same while a finger is down. In points.
struct TouchPoint {
  int id = 0;
  Vector2 at{};
};

/// In points.
struct Box {
  Vector2 min{};
  Vector2 max{};

  bool Contains(Vector2 point) const;
};

/// In points.
struct Circle {
  Vector2 centre{};
  float radius = 0.0f;

  bool Contains(Vector2 point) const;
};

/// By where the finger landed, and kept until it lifts.
enum class Owner { kWindow, kButton, kStick, kWorld };

/// The buttons go by their place in the list.
struct Zones {
  std::vector<Box> windows;
  std::vector<Circle> buttons;
  Box stick;
};

struct Finger {
  int id = 0;
  Owner owner = Owner::kWorld;
  /// The button it landed on, or -1.
  int button = -1;
  bool landing = true;
  Vector2 landed{};
  Vector2 at{};
  /// Where it was last frame.
  Vector2 was{};
  /// In seconds.
  float held = 0.0f;
  /// The farthest it's been from where it landed, in points.
  float strayed = 0.0f;
};

/// In seconds, for a lift within kStill of the landing.
inline constexpr float kTapSeconds = 0.3f;

/// In points, how far a still finger can wobble.
inline constexpr float kStill = 12.0f;

/// In seconds.
inline constexpr float kLongPress = 0.5f;

/// Kept by us, as a page tells the GUI of the first finger alone.
class Fingers {
 public:
  void Update(std::span<const TouchPoint> points, const Zones& zones,
              float seconds);

  /// For a gesture Android has taken, such as Back from the screen's edge.
  void Cancel() { down_.clear(); }

  const std::vector<Finger>& down() const { return down_; }

  /// The first finger down with the owner, or null.
  const Finger* Owned(Owner owner) const;

  bool Pressed(int button) const;

  bool Held(int button) const;

  bool lifted() const { return lifted_.has_value(); }
  std::optional<Vector2> lifted_at() const { return lifted_; }

  /// On one of the GUI's windows, in the frame it reaches half a second.
  std::optional<Vector2> long_press() const { return long_press_; }

  /// Where the stick's base was last.
  std::optional<Vector2> last_stick() const { return last_stick_; }

  std::optional<Vector2> tap() const { return tap_; }

  /// In points, while it's the world's one finger.
  Vector2 drag() const { return drag_; }

  /// Over one as two fingers spread, and under one as they close.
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

/// In points.
inline constexpr float kStickReach = 56.0f;

Vector2 StickKnob(Vector2 base, Vector2 thumb);

/// At full length, with x right and z toward the camera, or zero.
Vector3 StickMovement(Vector2 base, Vector2 thumb);

/// Past 75% of its reach.
bool StickRunning(Vector2 base, Vector2 thumb);

/// The thumb's buttons and walking zone on a touch screen.
struct TouchControls {
  Circle attack;
  Circle page;
  std::vector<Circle> skills;
  Box stick;
  /// Where the stick's ring shows before a thumb has held it.
  Circle stick_rest;

  /// The attack button first, then the page's, then the skills.
  std::vector<Circle> Buttons() const;
};

inline constexpr int kAttackButton = 0;
inline constexpr int kPageButton = 1;
inline constexpr int SkillButton(int skill) { return 2 + skill; }

TouchControls TouchControlsIn(Box screen);

void DrawStick(const Fingers& fingers, const TouchControls& controls);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_TOUCH_H_
