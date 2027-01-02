#ifndef NANOMMO_COMMON_CONTENT_RIG_H_
#define NANOMMO_COMMON_CONTENT_RIG_H_

#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "google/protobuf/repeated_ptr_field.h"

#include "common/content/rig.pb.h"
#include "common/content/skills.pb.h"

namespace nanommo {

/// Meters. Default for a rig without a height.
inline constexpr float kPersonHeight = 1.8f;

/// Track.joint for the tip of the weapon in the right hand.
inline constexpr std::string_view kBlade = "Blade";

absl::StatusOr<rig::Rig> ParseRig(std::string_view text);

/// Name of the right-hand copy of a mirrored joint, such as RightHand for
/// LeftHand. The same name for a joint in the middle.
std::string ToTheRight(std::string joint);

/// Unrolls the repeats of their moves.
absl::Status Unroll(google::protobuf::RepeatedPtrField<rig::Idle>& idles);

/// Checks the joints, builds, legs, gaits, moves and idles.
absl::Status CheckRig(const rig::Rig& rig);

/// Checks that a move goes forward in time on joints of the rig.
absl::Status CheckMove(const skills::Move& move, std::string_view name,
                       const rig::Rig& rig);

/// Checks the idles of the rig or of a body on it.
absl::Status CheckIdles(
    const google::protobuf::RepeatedPtrField<rig::Idle>& idles,
    const rig::Rig& rig);

/// Joints of a build, with the right-hand copy after each mirrored one. -1 for
/// the rig without a build.
std::vector<rig::Joint> Skeleton(const rig::Rig& rig, int build);

/// Includes the right-hand copies.
std::set<std::string> JointNames(const rig::Rig& rig);

/// Includes the right-hand copies. Same order as Gait.lands.
std::vector<rig::Leg> Legs(const rig::Rig& rig);

/// Includes the right-hand copies.
std::vector<skills::Track> Tracks(const skills::Move& move);

/// Milliseconds to the last key of the move and of the tracks in it.
uint32_t LengthOf(const skills::Move& move);

/// Meters.
float HeightOf(const rig::Rig& rig);

std::set<std::string> BonesOf(const skills::Move& move);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_RIG_H_
