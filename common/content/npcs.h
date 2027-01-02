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

/// Meters, from a player to an animal that they pet.
constexpr float kStrokeReach = 1.3f;

/// m/s, of an NPC whose Route has none.
constexpr float kPace = 1.4f;

/// Meters from the place of an NPC to a stop of the route, at most.
constexpr float kFarthestStop = 60.0f;

struct NpcTable {
  std::map<uint32_t, npcs::Kind> kinds;
  std::vector<npcs::Spawn> spawns;
};

/// CheckContent() checks the lands of spawns.
absl::StatusOr<NpcTable> ParseNpcs(std::string_view text);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_NPCS_H_
