#ifndef NANOMMO_COMMON_CONTENT_NPCS_H_
#define NANOMMO_COMMON_CONTENT_NPCS_H_

#include <cstdint>
#include <map>
#include <string_view>
#include <vector>

#include "absl/status/statusor.h"

#include "common/content/npcs.pb.h"

namespace nanommo {

/// Meters.
constexpr float kTalkReach = 4.0f;

struct NpcTable {
  std::map<uint32_t, npcs::Kind> kinds;
  std::vector<npcs::Spawn> spawns;
};

/// CheckContent() checks the lands of spawns.
absl::StatusOr<NpcTable> ParseNpcs(std::string_view text);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_NPCS_H_
