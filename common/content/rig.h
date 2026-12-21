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

/// In meters, for a rig without a height.
inline constexpr float kPersonHeight = 1.8f;

absl::StatusOr<rig::Rig> ParseRig(std::string_view text);

/// Checks the joints, builds, legs, gaits and moves against each other.
absl::Status CheckRig(const rig::Rig& rig);

/// The build's joints, each mirrored one followed by its twin on the right.
std::vector<rig::Joint> Skeleton(const rig::Rig& rig, int build);

/// With the twins on the right.
std::set<std::string> JointNames(const rig::Rig& rig);

/// The legs with their twins on the right, in the order the gaits' lands go.
std::vector<rig::Leg> Legs(const rig::Rig& rig);

/// In meters.
float HeightOf(const rig::Rig& rig);

std::set<std::string> BonesOf(const skills::Move& move);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_RIG_H_
