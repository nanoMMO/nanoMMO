#ifndef NANOMMO_COMMON_CONTENT_RIG_H_
#define NANOMMO_COMMON_CONTENT_RIG_H_

#include <string_view>
#include <vector>

#include "absl/status/statusor.h"
#include "common/content/rig.pb.h"

namespace nanommo {

/// The rig in text format, or what's wrong, such as an unknown field, a missing
/// or shared joint name, a parent after its child, two roots, a build moving an
/// unknown joint, a bad walk or run, or idle or death keys going back in time.
absl::StatusOr<rig::Rig> ParseRig(std::string_view text);

/// The joints of one of the rig's builds: each mirrored one followed by its
/// twin on the right, so each still comes after its parent, and where the
/// build moves them.
std::vector<rig::Joint> Skeleton(const rig::Rig& rig, int build);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_RIG_H_
