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

/// How tall a figure on a rig without a height stands, in m, as a person
/// does.
inline constexpr float kPersonHeight = 1.8f;

/// The rig in text format, or what's wrong with it, as CheckRig says.
absl::StatusOr<rig::Rig> ParseRig(std::string_view text);

/// What's wrong with the rig, such as a missing or shared joint name, a parent
/// after its child, two roots, a build moving an unknown joint, no legs, a leg
/// whose joints don't hang from each other, a bad walk or run, a gait landing
/// another number of legs than the rig has, a move turning a bone the rig
/// doesn't have, or keys going back in time.
absl::Status CheckRig(const rig::Rig& rig);

/// The joints of one of the rig's builds: each mirrored one followed by its
/// twin on the right, so each still comes after its parent, and where the
/// build moves them.
std::vector<rig::Joint> Skeleton(const rig::Rig& rig, int build);

/// The names of the rig's joints, with the twins on the right.
std::set<std::string> JointNames(const rig::Rig& rig);

/// The rig's legs, each mirrored one followed by its twin on the right, in
/// the order their gaits' lands go.
std::vector<rig::Leg> Legs(const rig::Rig& rig);

/// How tall a figure on the rig stands, in m.
float HeightOf(const rig::Rig& rig);

/// The bones the move turns by name, which a rig has to have.
std::set<std::string> BonesOf(const skills::Move& move);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_RIG_H_
