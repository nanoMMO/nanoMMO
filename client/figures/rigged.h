#ifndef NANOMMO_CLIENT_FIGURES_RIGGED_H_
#define NANOMMO_CLIENT_FIGURES_RIGGED_H_

#include <array>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/figures/legs.h"
#include "client/figures/moves.h"
#include "common/content/rig.pb.h"
#include "common/content/skills.pb.h"

namespace nanommo {

/// A move resolved to the bones of a model, in radians.
struct RiggedMove {
  struct Key {
    float ms = 0.0f;
    skills::Ease ease = skills::SMOOTH;
    /// By index into `bones`.
    std::vector<Vector3> angles;
    std::vector<Vector3> slides;
    Vector3 shift{0.0f, 0.0f, 0.0f};
  };
  struct Spot {
    float ms = 0.0f;
    skills::Ease ease = skills::SMOOTH;
    /// Bone that the spot moves with, or -1 for an offset.
    int on = -1;
    Vector3 at{0.0f, 0.0f, 0.0f};
    float pitch = 0.0f;
    float yaw = 0.0f;
    std::optional<Vector3> bend;
    /// `at` is from the target of a Mark, in meters of the world.
    bool target = false;
    float arc = 0.0f;
    /// 1 for a foot that follows its leg, and 0 for one on the ground.
    float loose = 0.0f;
  };
  struct Path {
    /// Index of a leg, or of an arm with 0 on the right.
    int limb = 0;
    bool foot = false;
    std::vector<Spot> spots;
  };

  std::vector<int> bones;
  std::vector<Key> keys;
  std::vector<Path> paths;
  /// Path of the tip of the blade.
  std::vector<Spot> blade;
  /// Meters that the body goes ahead.
  float ahead = 0.0f;
  /// Where the tip is without a target, at the first spot on one.
  Vector3 strikes{0.0f, 0.0f, 0.0f};
  float ms = 0.0f;
  /// Feet stay where they stand while the body moves over them.
  bool plants = false;
};

/// A move at a time, scaled by `share`.
struct PlayedMove {
  const RiggedMove* move = nullptr;
  float ms = 0.0f;
  float share = 1.0f;
};

/// What a blade is to reach, in the frame and the meters of the rig.
struct Mark {
  /// Tip of the weapon in the frame of the right hand.
  Vector3 tip{0.0f, 0.0f, 0.0f};
  /// Feet of the target. Moves strike where they do without it otherwise.
  std::optional<Vector3> at;
  /// Meters of the rig in one of the world.
  float metre = 1.0f;
};

/// Bones and proportions that moves need of a model.
///
/// ```
///   Moves, sway
///     |
///     +-- turns per bone ------> Turn()       forward kinematics
///     +-- tracks of the feet --> ReachFoot()  from the hips to the ground
///     +-- track of the blade --> Reach()      arm and wrist to the target
///     +-- tracks of the hands -> Reach()      from the shoulders
///     |
///     v
///   Model.currentPose
/// ```
class Rigging {
 public:
  Rigging() = default;
  /// Without a build, points on the body are at the rig's girth.
  Rigging(const rig::Rig& rig, const std::optional<rig::Build>& build,
          const Model& model);

  RiggedMove Of(const skills::Move& move, bool mirrored = false) const;

  /// Also plants the feet and adds the steps for a body that surges ahead,
  /// except for legs that the move turns or has tracks for.
  ///
  /// ```
  ///   body     leaves ------> arrives     leaves -------> back
  ///   feet a     +---- step ---->|           +-- step -->|
  ///   feet b        +---- step ---->|           +-- step -->|
  /// ```
  RiggedMove Stepping(const skills::Move& move, bool mirrored = false) const;

  /// Adds the moves in order to the current pose of the model, which has the
  /// bones of the one given before. Lengths are in meters of the rig, which
  /// scale with the figure. The caller works out the matrices with
  /// SkinBones().
  void Pose(std::span<const PlayedMove> moves, const Bend& sway, Model& model,
            const Mark* mark = nullptr) const;

  /// The hands' part of Pose(), for a pose whose bones have already turned.
  void Grip(std::span<const PlayedMove> moves, Model& model) const;

  /// Sets RiggedMove.strikes, with the model in the pose that the move starts
  /// from.
  void Measure(RiggedMove& move, Vector3 tip, Model& model) const;

  const std::vector<LegBones>& legs() const { return legs_; }
  const std::array<ArmBones, 2>& arms() const { return arms_; }

 private:
  /// The steps of Pose().
  class Posing;

  /// Scale of points on a bone, across and in depth.
  struct Girth {
    float across = 1.0f;
    float deep = 1.0f;
  };

  /// Bends the arm and the wrist for the tip of the blade.
  void Strike(const PlayedMove& played, const Mark& mark, Model& model) const;

  Joints joints_{};
  Hinges hinges_;
  std::vector<LegBones> legs_;
  std::array<ArmBones, 2> arms_;
  std::vector<std::string> names_;
  std::vector<int> mirror_;
  /// Meters from the shoulder to the wrist.
  float arm_ = 0.0f;
  /// Meters.
  std::vector<Vector3> bind_;
  /// Meters. The bind pose without the shifts of the build, which the places of
  /// moves are given in.
  std::vector<Vector3> unshifted_;
  std::vector<Girth> girths_;
  /// Meters that thicker arms stay further out.
  float padding_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_RIGGED_H_
