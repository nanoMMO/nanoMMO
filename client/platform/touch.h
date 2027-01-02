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

struct Zones {
  std::vector<Box> windows;
  std::vector<Circle> buttons;
  Box stick;
  float pixels_per_point = 1.0f;
};

struct Finger {
  int id = 0;
  Owner owner = Owner::kWorld;
  /// Index into Zones::buttons, -1 if none.
  int button = -1;
  bool landing = true;
  Vector2 landed{};
  Vector2 at{};
  Vector2 was{};
  /// Seconds.
  float held = 0.0f;
  float strayed = 0.0f;
};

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
///    |  Input::Read(TouchControls)
///    v
///  Fingers::Update(points, zones)
///    |
///    +-- kWindow --> ImGui, long_press() -> right click
///    +-- kButton --> AttackDiscHeld(), Jumping(), Dashing(), Rising(),
///    |               Hotbar::BuildArcs()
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

  const Finger* Owned(Owner owner) const;

  bool Pressed(int button) const;

  bool Held(int button) const;

  bool lifted() const { return lifted_.has_value(); }
  std::optional<Vector2> lifted_at() const { return lifted_; }

  /// Set once, in the frame a finger on a window has been held for kLongPress.
  std::optional<Vector2> long_press() const { return long_press_; }

  std::optional<Vector2> last_stick() const { return last_stick_; }

  std::optional<Vector2> tap() const { return tap_; }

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

Vector2 StickKnob(Vector2 base, Vector2 thumb, float pixels_per_point = 1.0f);

/// Unit vector, x to the right, z toward the camera. Zero in the dead zone.
Vector3 StickMovement(Vector2 base, Vector2 thumb,
                      float pixels_per_point = 1.0f);

bool StickRunning(Vector2 base, Vector2 thumb, float pixels_per_point = 1.0f);

struct TouchControls {
  Circle attack;
  Circle page;
  Circle jump;
  Circle dash;
  Circle drink;
  std::vector<Circle> skills;
  Box stick;
  Circle stick_rest;
  float pixels_per_point = 1.0f;

  /// Ordered as attack, page, jump, dash, drink, skills. See SkillButton().
  std::vector<Circle> Buttons() const;
};

inline constexpr int kAttackButton = 0;
inline constexpr int kPageButton = 1;
/// Above the attack disc.
inline constexpr int kJumpButton = 2;
/// To the left of the attack disc.
inline constexpr int kDashButton = 3;
/// Beyond the skills.
inline constexpr int kDrinkButton = 4;
inline constexpr int SkillButton(int skill) { return 5 + skill; }

/// While swimming, when attacks and skills are refused.
inline constexpr int kDiveButton = kDashButton;
inline constexpr int kRiseButton = kJumpButton;

TouchControls TouchControlsIn(Box screen, float pixels_per_point = 1.0f);

void DrawStick(const Fingers& fingers, const TouchControls& controls);

/// `cooling` is the share left of the cooldown of a dash.
void DrawMoveDiscs(const Fingers& fingers, const TouchControls& controls,
                   float cooling);

/// In place of DrawMoveDiscs() and Hotbar::BuildArcs() while swimming.
void DrawSwimDiscs(const Fingers& fingers, const TouchControls& controls);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_TOUCH_H_
