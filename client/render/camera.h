#ifndef NANOMMO_CLIENT_RENDER_CAMERA_H_
#define NANOMMO_CLIENT_RENDER_CAMERA_H_

#include <algorithm>
#include <limits>
#include <optional>
#include <span>

#include <raylib.h>

#include "common/terrain/ground.h"
#include "common/terrain/terrain.h"

namespace nanommo {

Camera3D GameCamera();

/// Oriented box that blocks the camera, such as a house. `right` is the local x
/// axis. The sides lean in by lean_x and lean_z meters at the top, for a roof.
struct Bulk {
  Vector3 at{};
  Vector3 right{1.0f, 0.0f, 0.0f};
  float half_x = 0.0f;
  float half_z = 0.0f;
  float low = 0.0f;
  float high = 0.0f;
  float lean_x = 0.0f;
  float lean_z = 0.0f;
  /// Index into Terrain::rooms() of its house, or -1.
  int room = -1;
};

/// The camera goes this far back through the rock round the canyons, whose
/// walls are drawn from the front alone. Meters.
inline constexpr float kThroughRock = 8.0f;

/// Meters along a ray to the rock round the canyons, or `far`. Goes up to
/// kThroughRock into it, but not out on its other side. `way` is a unit vector.
///
/// ```
///     player              rock
///       o - - - - - - - -|####*####|- - -
///       |-- to the rock -|    |
///       |--- kThroughRock ----|
/// ```
float ClearFor(Vector3 from, Vector3 way, float far, const Terrain& terrain);

/// Meters along a ray to the first box, or `far`. `way` is a unit vector. Goes
/// through the boxes of the house at `inside`, unless it's -1. `spread` makes
/// the boxes wider by that many meters per meter along the ray.
float ClearFor(Vector3 from, Vector3 way, float far,
               std::span<const Bulk> bulks, int inside = -1,
               float spread = 0.0f);

/// Whether a box is between the eye and a player at `target`.
bool Hides(const BoundingBox& box, Vector3 eye, Vector3 target);

/// Critically damped spring, exact at each frame rate. Within 2 % of the goal
/// after about 3 times `time` seconds.
float Damped(float value, float goal, float& speed, float time, float seconds);

/// Third-person orbit camera. Raises the pitch behind houses, and moves closer
/// to the player if a wall is still in the way. It gives way at once and goes
/// back only once the way has been clear for kHolds, so a row of houses doesn't
/// pump it in and out. Nearer than kHoldsFrom it waits for less.
///
/// ```
///                      *  first pitch with kCornered clear,
///                    /    in steps of 4 degrees
///                  /
///                /  +--------+
///              /    |  Bulk  |
///     target o - - -|- - - - |- - *  set pitch
///            |      |        |
///     -------+------+--------+-------- ground
/// ```
///
/// With a wall right behind the player it climbs the wall, and looks at a place
/// ahead of them in the same direction, or steeper to keep them in the picture.
/// Under a roof it comes in close.
///
/// ```
///                  * |####
///                 /  |####
///                /   |####
///               +   o|####   + what it looks at, o the chest
///     --------------++------- ground
/// ```
class FollowCamera {
 public:
  static constexpr float kNearest = 4.0f;
  static constexpr float kFarthest = 40.0f;
  /// Clear distance in meters that makes a pitch acceptable.
  static constexpr float kCornered = 1.6f;
  /// Seconds.
  static constexpr float kHolds = 0.9f;
  /// Meters.
  static constexpr float kHoldsFrom = 5.0f;

  /// Angles in radians. zoom is a relative change of the target distance.
  /// Smoothing is exponential and independent of the frame rate. `inside` is
  /// the player's house from HouseCut, or -1.
  void Update(Vector3 player, float turn, float tilt, float zoom,
              const WorldGround& ground, std::span<const Bulk> bulks,
              float seconds, int inside = -1);

  /// Meters that the player is under the place where they would float. The
  /// camera follows a diver under the surface, and keeps clear of it otherwise.
  ///
  /// ```
  ///      *  over(dive < kComesUp)
  ///   ~~~~~~~~~~~~~~~~~~~~~~~~~~~~  kClearOfWater to both sides
  ///      *  under(dive > kGoesUnder)     o  diver
  /// ```
  void set_dive(float meters) { dive_ = meters; }
  /// Meters over the ground for a player in the air, whose height the view then
  /// leaves alone. nullopt on foot.
  void set_aloft(std::optional<float> aloft) { aloft_ = aloft; }

  /// Puts the camera behind a player with this yaw. Radians.
  void Face(float yaw) { yaw_ = yaw + PI; }

  /// Turns by this much in about 0.7 s, unless the player turns the camera in
  /// the meantime. Radians.
  void TurnBy(float radians) {
    left_ = radians;
    leaving_ = 0.0f;
  }
  /// What is left of it.
  float left_to_turn() const { return left_; }

  /// Rotates a direction from camera space to world space around the y axis.
  Vector3 Relative(Vector3 direction) const;

  /// Meters from the player's chest, after collision.
  float distance() const {
    return std::min(distance_ * (1.0f - shut_.at) - tight_, room_);
  }

  /// The set angles and distance, before collision.
  float yaw() const { return yaw_; }
  float pitch() const { return pitch_; }
  float wanted() const { return wanted_; }

  const Camera3D& camera() const { return camera_; }

 private:
  /// Seconds.
  struct Pace {
    float gives_way = 0.0f;
    float goes_back = 0.0f;
    float holds = kHolds;
  };

  /// Grows at once and goes back after a wait.
  struct Yielding {
    float at = 0.0f;
    float goal = 0.0f;
    float speed = 0.0f;
    float wait = 0.0f;

    void Update(float wanted, bool urgent, const Pace& pace, float seconds);
  };

  /// Lowest pitch from the set one up that keeps kIndoors to the walls of a
  /// castle, or the one with the most room.
  ///
  /// ```
  ///     ____________ ceiling
  ///    |     *         raised
  ///    |    /
  ///    | * /           set pitch, against the wall
  ///    |  o  target
  /// ```
  float Indoors(Vector3 target, const Storeys& storeys) const;

  struct Perch {
    /// Radians.
    float pitch = 0.0f;
    /// Meters.
    float distance = 0.0f;
  };
  /// Lowest pitch from the set one up that looks over the ground behind the
  /// player. Comes in closer where the steepest pitch doesn't.
  ///
  /// ```
  ///                     * raised
  ///                 /  ___________
  ///             /    /     * set pitch, over the ground but out of sight
  ///         /      /
  ///     o  _______/
  /// ```
  Perch OverHills(Vector3 target, const WorldGround& ground) const;

  /// The chest of the player in kForesees, at the speed of the last moments,
  /// or as far as they can walk that way.
  ///
  /// ```
  ///     |####|
  ///     |####|        * camera now
  ///     |####|  <--- /
  ///      .          /
  ///       .        /
  ///        + <--- o      the house is in the way of the next one
  /// ```
  Vector3 Foresee(Vector3 target, const WorldGround& ground, float seconds);

  /// Keeps the camera on its side of the water.
  Vector3 Submerge(Vector3 position, Vector3 target, const WorldGround& ground,
                   float seconds);

  float yaw_ = 0.0f;
  /// Of TurnBy(), in radians, and their speed.
  float left_ = 0.0f;
  float leaving_ = 0.0f;
  /// Radians.
  float pitch_ = 22.0f * DEG2RAD;
  /// Meters, current and target distance set by zoom.
  float distance_ = 15.0f;
  float wanted_ = 15.0f;
  /// Share of the distance behind a house, and the added pitch in radians.
  Yielding shut_;
  /// Meters nearer than `shut_` goes, with the wall closer to the player.
  float tight_ = 0.0f;
  float tightens_ = 0.0f;
  Yielding raised_;
  /// 1 with a wall right behind the player.
  Yielding climbs_;
  /// Target of the last call, and the level speed of it in m/s.
  std::optional<Vector3> last_;
  Vector3 speed_{};
  /// Radians per second that the view turns at.
  float spin_ = 0.0f;
  std::optional<float> aloft_;
  /// Height that the player took off from, or the ground under them if lower.
  float foothold_ = 0.0f;
  /// Height of the target, which smooths steps and bumps.
  float height_ = std::numeric_limits<float>::quiet_NaN();
  float climb_ = 0.0f;
  /// Clear distance inside a castle, in meters.
  float room_ = std::numeric_limits<float>::max();
  float dive_ = 0.0f;
  bool dives_ = false;
  /// Share of the way from over the surface to under it.
  float sunken_ = 0.0f;
  float sinking_ = 0.0f;
  /// Meters behind the player that are deep enough for the camera.
  float berth_ = 0.0f;
  float berthing_ = 0.0f;
  Camera3D camera_ = GameCamera();
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CAMERA_H_
