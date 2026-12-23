#ifndef NANOMMO_COMMON_CONTENT_RIG_H_
#define NANOMMO_COMMON_CONTENT_RIG_H_

#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "common/content/rig.pb.h"
#include "common/content/skills.pb.h"

namespace nanommo {

/// Meters. Default for a rig without a height.
inline constexpr float kPersonHeight = 1.8f;

absl::StatusOr<rig::Rig> ParseRig(std::string_view text);

/// Checks the joints, builds, legs, gaits and moves.
absl::Status CheckRig(const rig::Rig& rig);

/// Joints of a build, with the right-hand copy after each mirrored one. -1 for
/// the rig without a build.
std::vector<rig::Joint> Skeleton(const rig::Rig& rig, int build);

/// Includes the right-hand copies.
std::set<std::string> JointNames(const rig::Rig& rig);

/// Includes the right-hand copies. Same order as Gait.lands.
std::vector<rig::Leg> Legs(const rig::Rig& rig);

/// Meters.
float HeightOf(const rig::Rig& rig);

std::set<std::string> BonesOf(const skills::Move& move);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_RIG_H_
