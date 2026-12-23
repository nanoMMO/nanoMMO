#ifndef NANOMMO_CLIENT_FIGURES_WINGS_H_
#define NANOMMO_CLIENT_FIGURES_WINGS_H_

#include <vector>

#include <raylib.h>

#include "common/content/rig.pb.h"

namespace nanommo {

/// rig::Wings::Pose, with the angles in degrees.
struct WingPose {
  float open = 0.0f;
  float raise = 0.0f;
  float curl = 0.0f;
  float twist = 0.0f;
  float flex = 0.0f;
  float spread = 1.0f;
};

WingPose Mix(const WingPose& from, const WingPose& to, float share);

/// Poses the bones of a pair of feathered wings.
///
/// ```
///   WingPose --> arm      shoulder, elbow, wrist    in the plane of the wing
///                  |
///                  +----> feathers                  on the arm, fanned out
///                  |
///                  +----> the right wing            mirrored
/// ```
class FeatheredWings {
 public:
  FeatheredWings() = default;
  FeatheredWings(const rig::Wings& wings, const Model& model);

  bool empty() const { return arm_.empty(); }

  const WingPose& folded() const { return folded_; }

  /// `beats` counts them, `deep` is the share of the beat against the glide,
  /// and `sinks` that of the sink.
  WingPose Flying(float beats, float deep, float sinks) const;

  /// Replaces the bones of both wings, from the pose of the body that they are
  /// on.
  void Pose(const WingPose& pose, const ModelSkeleton& skeleton,
            Transform* bones) const;

 private:
  struct Bone {
    int left = -1;
    int right = -1;
    float open = 0.0f;
    float folded = 0.0f;
    /// Of a feather, from 0 at the shoulder by one per bone of the arm.
    float along = 0.0f;
  };
  struct Key {
    float at = 0.0f;
    WingPose pose;
  };

  WingPose Beat(float at) const;

  int body_ = -1;
  std::vector<Bone> arm_;
  std::vector<Bone> feathers_;
  /// Meters.
  std::vector<float> lengths_;
  float stack_ = 0.0f;
  WingPose folded_;
  WingPose glide_;
  WingPose sink_;
  std::vector<Key> beat_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_WINGS_H_
