#ifndef NANOMMO_CLIENT_PLATFORM_TOUCH_H_
#define NANOMMO_CLIENT_PLATFORM_TOUCH_H_

#include <optional>
#include <span>
#include <vector>

#include <raylib.h>

namespace nanommo {

/// id is stable while the finger is down.
struct TouchPoint {
  int id = 0;
  Vector2 at{};
};

struct Box {
  Vector2 min{};
  Vector2 max{};

  bool Contains(Vector2 point) const;
};

struct Circle {
  Vector2 centre{};
  float radius = 0.0f;

  bool Contains(Vector2 point) const;
};

/// Decided at touch-down and kept until the finger lifts.
enum class Owner { kWindow, kButton, kStick, kWorld };

/// Hit areas. Buttons are identified by index.
struct Zones {
  std::vector<Box> windows;
  std::vector<Circle> buttons;
  Box stick;
};

struct Finger {
  int id = 0;
  Owner owner = Owner::kWorld;
  /// Index into Zones::buttons, -1 if none.
  int button = -1;
  bool landing = true;
  Vector2 landed{};
  Vector2 at{};
  /// Position in the last frame.
  Vector2 was{};
  /// Seconds.
  float held = 0.0f;
  /// Largest distance from landed.
  float strayed = 0.0f;
};

/// Seconds. Longest tap.
inline constexpr float kTapSeconds = 0.3f;

/// Points. Movement below this still counts as a tap or a long press.
inline constexpr float kStill = 12.0f;

/// Seconds.
inline constexpr float kLongPress = 0.5f;

/// Tracks all fingers, once per frame. Positions are in screen coordinates,
/// which are points in a browser and pixels on Android. The owner of a finger
/// is fixed at touch-down, by the first zone below that matches.
///
/// ```
///  raylib touch points
///    |  ReadTouch(TouchControls)
///    v
///  Fingers::Update(points, zones)
///    |
///    +-- kWindow --> ImGui, long_press() -> right click
///    +-- kButton --> Attacking(), Hotbar::BuildArcs()
///    +-- kStick  --> Movement(), Running()
///    +-- kWorld  --> one finger   tap()   -> ClickedWorld(), WalkHere()
///                                 drag()  -> CameraTurn(), CameraTilt()
///                    two fingers  pinch() -> CameraZoom()
/// ```
///
/// ImGui gets the first finger alone, as the mouse.
class Fingers {
 public:
  void Update(std::span<const TouchPoint> points, const Zones& zones,
              float seconds);

  /// For ACTION_CANCEL, when Android takes over a gesture such as Back.
  void Cancel() { down_.clear(); }

  const std::vector<Finger>& down() const { return down_; }

  /// The first finger with this owner, nullptr if none.
  const Finger* Owned(Owner owner) const;

  bool Pressed(int button) const;

  bool Held(int button) const;

  bool lifted() const { return lifted_.has_value(); }
  std::optional<Vector2> lifted_at() const { return lifted_; }

  /// Set once, in the frame a finger on a window has been held for kLongPress.
  std::optional<Vector2> long_press() const { return long_press_; }

  /// Last touch-down position on the stick.
  std::optional<Vector2> last_stick() const { return last_stick_; }

  std::optional<Vector2> tap() const { return tap_; }

  /// Movement in this frame of a single finger on the world.
  Vector2 drag() const { return drag_; }

  /// Ratio of finger distances to the last frame. Above 1 when they spread.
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

/// Points.
inline constexpr float kStickReach = 56.0f;

Vector2 StickKnob(Vector2 base, Vector2 thumb);

/// Unit vector, x to the right, z toward the camera. Zero in the dead zone.
Vector3 StickMovement(Vector2 base, Vector2 thumb);

/// True past 75 % of kStickReach.
bool StickRunning(Vector2 base, Vector2 thumb);

/// Layout of the on-screen controls.
struct TouchControls {
  Circle attack;
  Circle page;
  std::vector<Circle> skills;
  Box stick;
  /// Position of the stick before its first use.
  Circle stick_rest;

  /// Ordered as attack, page, skills. See SkillButton().
  std::vector<Circle> Buttons() const;
};

inline constexpr int kAttackButton = 0;
inline constexpr int kPageButton = 1;
inline constexpr int SkillButton(int skill) { return 2 + skill; }

TouchControls TouchControlsIn(Box screen);

void DrawStick(const Fingers& fingers, const TouchControls& controls);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_TOUCH_H_
